# 两个构建均为 Release。每轮使用新目录，绝不把用户数据库或缓存带进测试进程。
[CmdletBinding()]
param(
  [Parameter(Mandatory)] [string] $Original,
  [ValidateSet('Render', 'Idle', 'Both')] [string] $Mode = 'Both',
  [ValidateRange(1, 20)] [int] $Rounds = 5,
  [ValidateRange(2, 120)] [int] $Seconds = 6
)
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path -LiteralPath "$PSScriptRoot/..").Path
$stamp = Get-Date -Format 'yyyyMMdd-HHmmss-fff'
$out = (New-Item -ItemType Directory -Path "$root/build-results/$stamp").FullName
$bench = @{ old = "$root/build-baseline"; new = "$root/build-verify" }
$release = @{ old = "$Original/output"; new = "$root/output" }
if (-not ('MusicPerfWindow' -as [type])) {
  Add-Type -Path "$PSScriptRoot/MusicPerfWindow.cs"
}

function Get-SampleMedian([double[]]$Values) {
  if ($Values.Length -eq 0) { throw '没有有效样本。' }
  $sorted = $Values | Sort-Object
  $mid = [int][math]::Floor($Values.Length / 2)
  if ($Values.Length % 2) { return $sorted[$mid] }
  return ($sorted[$mid] + $sorted[$mid - 1]) / 2
}

function Invoke-FrameTest([string]$Version, [int]$Round) {
  $dir = $bench[$Version]
  $test = (New-Item -ItemType Directory -Path "$dir/frames-$stamp-$Round").FullName
  Copy-Item -LiteralPath "$dir/resources" -Destination $test -Recurse
  $p = Start-Process -FilePath "$dir/yuri-music.exe" -WorkingDirectory $test -ArgumentList '--bench' -PassThru -WindowStyle Hidden
  if (-not $p.WaitForExit(75000)) {
    $p.Kill()
    throw "渲染测试超时，见 $test"
  }
  if ($p.ExitCode) { throw "渲染测试退出码 $($p.ExitCode)，见 $test" }
  $dest = (New-Item -ItemType Directory -Path "$out/$Version-$Round").FullName
  Copy-Item -LiteralPath "$test/frames.csv","$test/device.txt","$test/home.png","$test/playing.png","$test/detail.png" -Destination $dest
  $rows = Import-Csv -LiteralPath "$dest/frames.csv"
  $times = Get-Content -LiteralPath "$dest/device.txt"
  foreach ($scene in 'home','playing','detail') {
    $samples = @($rows | Where-Object scene -eq $scene)
    if ($samples.Count -ne 360) { throw "$Version/$scene 样本不完整" }
    $cpu = [double[]]$samples.cpu_ms | Sort-Object
    $gpu = [double[]]$samples.gpu_ms | Sort-Object
    $line = $times | Where-Object { $_.StartsWith("$scene wall ms/frame ") }
    [pscustomobject]@{
      version = $Version
      round = $Round
      scene = $scene
      samples = $samples.Count
      adapter = $times[0]
      cpu_ms = Get-SampleMedian $cpu
      gpu_ms = Get-SampleMedian $gpu
      cpu_p95 = $cpu[341]
      gpu_p95 = $gpu[341]
      wall_ms = [double]($line.Split(' ')[-1])
    } | Export-Csv -LiteralPath "$out/render.csv" -Append
  }
}

function Invoke-IdleTest([string]$Version, [int]$Round) {
  $dir = $release[$Version]
  $test = (New-Item -ItemType Directory -Path "$out/idle-$Version-$Round").FullName
  Copy-Item -LiteralPath "$dir/yuri-music.exe" -Destination $test
  Get-ChildItem -LiteralPath $dir -File -Filter '*.dll' | Copy-Item -Destination $test
  Copy-Item -LiteralPath "$dir/resources" -Destination $test -Recurse
  $proc = Start-Process -FilePath "$test/yuri-music.exe" -WorkingDirectory $test -PassThru -WindowStyle Hidden
  $hwnd = [IntPtr]::Zero
  try {
    $limit = [Diagnostics.Stopwatch]::StartNew()
    do {
      if ($proc.HasExited) { throw "$Version 意外退出 $($proc.ExitCode)" }
      [Threading.Thread]::Sleep(40)
      $hwnd = [MusicPerfWindow]::Find($proc.Id)
    } while ($hwnd -eq [IntPtr]::Zero -and $limit.Elapsed.TotalSeconds -lt 10)
    if ($hwnd -eq [IntPtr]::Zero -or -not [MusicPerfWindow]::Resize($hwnd)) {
      throw "$Version 未找到测试窗口或无法调整其尺寸。"
    }
    # 首次启动时 Windows 可能尚在调整自绘标题栏的非客户区。
    [Threading.Thread]::Sleep(1200)
    if (-not [MusicPerfWindow]::Resize($hwnd)) { throw "无法设置客户区尺寸。" }
    [Threading.Thread]::Sleep(1800)
    $rect = [MusicPerfWindow]::Client($hwnd)
    $visible = [MusicPerfWindow]::IsWindowVisible($hwnd)
    $dpi = [MusicPerfWindow]::GetDpiForWindow($hwnd)
    $proc.Refresh()
    $startCpu = $proc.TotalProcessorTime
    $watch = [Diagnostics.Stopwatch]::StartNew()
    $memory = for ($i=0; $i -lt $Seconds * 4; ++$i) {
      [Threading.Thread]::Sleep(250)
      $proc.Refresh()
      if ($proc.HasExited) { throw "$Version 空闲测试期间退出 $($proc.ExitCode)" }
      [pscustomobject]@{ ws = $proc.WorkingSet64 / 1MB; private = $proc.PrivateMemorySize64 / 1MB }
    }
    $cpu = ($proc.TotalProcessorTime - $startCpu).TotalSeconds
    $elapsed = $watch.Elapsed.TotalSeconds
    $threads = $proc.Threads.Count
    $handles = $proc.HandleCount
    $responsive = $proc.Responding
  } finally {
    if (-not $proc.HasExited) {
      [MusicPerfWindow]::Close($hwnd, $proc.Id)
      if (-not $proc.WaitForExit(8000)) { $proc.Kill(); $proc.WaitForExit() }
    }
  }
  [pscustomobject]@{
    version = $Version
    round = $Round
    width = $rect.Width
    height = $rect.Height
    dpi = $dpi
    visible = $visible
    responding = $responsive
    seconds = $elapsed
    cpu_s = $cpu
    cpu_percent_single = 100 * $cpu / $elapsed
    logical_cpus = [Environment]::ProcessorCount
    working_mib = Get-SampleMedian $memory.ws
    private_mib = Get-SampleMedian $memory.private
    threads = $threads
    handles = $handles
    image_bytes = (Get-Item -LiteralPath "$test/yuri-music.exe").Length
    exit_code = $proc.ExitCode
  } | Export-Csv -LiteralPath "$out/idle.csv" -Append
}

Write-Output "结果目录 $out"
for ($round = 1; $round -le $Rounds; ++$round) {
  $order = if ($round % 2) { 'old','new' } else { 'new','old' }
  foreach ($version in $order) {
    Write-Output "第 $round 轮 $version"
    if ($Mode -ne 'Idle') { Invoke-FrameTest $version $round }
    if ($Mode -ne 'Render') { Invoke-IdleTest $version $round }
  }
}
