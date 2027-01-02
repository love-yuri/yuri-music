# 分别用两个独立的 Windows 发行包测试首页动画，不读取原目录中的任何用户数据。
[CmdletBinding()]
param(
  [Parameter(Mandatory)] [string] $Before,
  [string] $After = "$PSScriptRoot/../output",
  [ValidateRange(1,8)] [int] $Rounds = 3
)
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path -LiteralPath "$PSScriptRoot/..").Path
$stamp = Get-Date -Format 'yyyyMMdd-HHmmss-fff'
$out = (New-Item -ItemType Directory -Path "$root/build-results/hover-$stamp").FullName
$source = @{before=$Before; after=$After}
if (-not ('MusicPerfWindow' -as [type])) { Add-Type -Path "$PSScriptRoot/MusicPerfWindow.cs" }

function Write-MemorySample([string]$Stage) {
  $proc.Refresh()
  if ($proc.HasExited) { throw "窗口已退出 $($proc.ExitCode)" }
  $rect = [MusicPerfWindow]::Client($hwnd)
  [pscustomobject]@{
    version = $Version
    round = $Round
    stage = $Stage
    width = $rect.Width
    height = $rect.Height
    dpi = [MusicPerfWindow]::GetDpiForWindow($hwnd)
    working_mib = $proc.WorkingSet64 / 1MB
    private_mib = $proc.PrivateMemorySize64 / 1MB
    peak_mib = $proc.PeakWorkingSet64 / 1MB
    cpu_s = $proc.TotalProcessorTime.TotalSeconds
  } | Export-Csv -LiteralPath "$out/hover.csv" -Append
}

function Invoke-HoverTest([string] $Version, [int] $Round) {
  $dir = (Resolve-Path -LiteralPath $source[$Version]).Path
  $sandbox = (New-Item -ItemType Directory -Path "$out/$Version-$Round").FullName
  Copy-Item -LiteralPath "$dir/yuri-music.exe", "$dir/resources" -Destination $sandbox -Recurse
  Get-ChildItem -LiteralPath $dir -File -Filter '*.dll' | Copy-Item -Destination $sandbox
  $hwnd = [IntPtr]::Zero
  $proc = Start-Process -FilePath "$sandbox/yuri-music.exe" -WorkingDirectory $sandbox -WindowStyle Hidden -PassThru
  try {
    $deadline = [Diagnostics.Stopwatch]::StartNew()
    do {
      if ($proc.HasExited) { throw "启动失败 $($proc.ExitCode)" }
      [Threading.Thread]::Sleep(40)
      $hwnd = [MusicPerfWindow]::Find($proc.Id)
    } while ($hwnd -eq [IntPtr]::Zero -and $deadline.Elapsed.TotalSeconds -lt 10)
    if ($hwnd -eq [IntPtr]::Zero -or -not [MusicPerfWindow]::ShowForTest($hwnd, $proc.Id)) {
      throw '测试窗口不可用'
    }
    [Threading.Thread]::Sleep(1400)
    if (-not [MusicPerfWindow]::ShowForTest($hwnd, $proc.Id)) { throw '窗口尺寸调整失败' }
    [Threading.Thread]::Sleep(1000)
    Write-MemorySample 'start'
    for ($i = 1; $i -le 3; $i++) {
      foreach ($point in @(@(610,235),@(380,452),@(844,452))) {
        if (-not [MusicPerfWindow]::Press($hwnd, $proc.Id, $point[0], $point[1], $true)) { throw '鼠标按下失败' }
        [Threading.Thread]::Sleep(345)
        if (-not [MusicPerfWindow]::Press($hwnd, $proc.Id, 190, 39, $false)) { throw '鼠标抬起失败' }
        [Threading.Thread]::Sleep(345)
      }
      Write-MemorySample "cycle-$i"
    }
    [Threading.Thread]::Sleep(1000)
    Write-MemorySample 'end'
  } finally {
    if (-not $proc.HasExited) {
      [MusicPerfWindow]::Close($hwnd, $proc.Id)
      if (-not $proc.WaitForExit(8000)) { $proc.Kill(); $proc.WaitForExit() }
    }
  }
  if ($proc.ExitCode) { throw "$Version 退出失败 $($proc.ExitCode)" }
}

Write-Output "结果目录 $out"
for ($index=1; $index -le $Rounds; $index++) {
  $order = if ($index % 2) { 'before','after' } else { 'after','before' }
  foreach ($name in $order) {
    Invoke-HoverTest $name $index
    Import-Csv -LiteralPath "$out/hover.csv" | Select-Object -Last 1 | Format-Table -Property version,round,working_mib,private_mib,peak_mib,cpu_s
  }
}
