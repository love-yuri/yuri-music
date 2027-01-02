# 使用临时数据库和离屏 GPU 测量。可选账号只读挂载，测试记录仅包含内存、数量和耗时。
[CmdletBinding()]
param(
  [string] $ProfilePath,
  [switch] $Stress
)
$ErrorActionPreference = 'Stop'
$build = (Resolve-Path -LiteralPath "$PSScriptRoot/../build-verify").Path
$run = (New-Item -ItemType Directory -Path "$build/usage-$(Get-Date -Format 'yyyyMMdd-HHmmss-fff')").FullName
$saved = $env:YURI_MUSIC_TEST_PROFILE
try {
  $env:YURI_MUSIC_TEST_PROFILE = if ($ProfilePath) { (Resolve-Path -LiteralPath $ProfilePath).Path } else { $null }
  $mode = if ($Stress) { '--memory-stress' } else { '--memory' }
  $proc = Start-Process -FilePath "$build/yuri-music.exe" -WorkingDirectory $run -ArgumentList $mode -WindowStyle Hidden -PassThru -Wait
  Write-Output "测量文件 $run/usage.csv"
  Get-Content -LiteralPath "$run/usage.log"
  if ($proc.ExitCode) { throw "内存测量失败 $($proc.ExitCode)" }
  Import-Csv -LiteralPath "$run/usage.csv" | Where-Object { $_.stage -in 'home','theme-20','leave-3','loaded','after-covers','playing','stopped' } | Format-Table
} finally {
  $env:YURI_MUSIC_TEST_PROFILE = $saved
}
