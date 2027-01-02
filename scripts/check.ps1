# 验证同一组 YUC 源码、项目子库和应用。环境变量改动只在本次检查内生效。
[CmdletBinding()]
param(
  [string] $YucRoot,
  [ValidateRange(1, 64)] [int] $Jobs = 8
)
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path -LiteralPath "$PSScriptRoot/..").Path
if (-not $YucRoot) {
  $publish = Split-Path -Parent (Get-Command yuc.exe -CommandType Application | Select-Object -First 1).Source
  $YucRoot = Split-Path -Parent $publish
}
$tests = (Resolve-Path -LiteralPath "$YucRoot/tests/Yuc.Tests.csproj").Path
$savedSdk = $env:PIXEL_JOURNEY_ROOT
$savedProfile = $env:YURI_MUSIC_TEST_PROFILE
Push-Location -LiteralPath $root
try {
  # YUC 的测试默认会向父目录寻找 pixel-journey，可能找到其他项目的旧版。
  $env:PIXEL_JOURNEY_ROOT = (Resolve-Path -LiteralPath "$root/libs/pixel-journey").Path
  $env:YURI_MUSIC_TEST_PROFILE = $null
  dotnet run --project $tests -c Release
  if ($LASTEXITCODE) { throw 'YUC 回归失败。' }
  Push-Location -LiteralPath $env:PIXEL_JOURNEY_ROOT
  try {
    yuc types --check
    if ($LASTEXITCODE) { throw 'UI 库类型声明需要更新。' }
  } finally { Pop-Location }
  # 模板只由 YUC 校验；原生声明仅供 CLion 补全。
  $views = Get-ChildItem -LiteralPath "$root/src" -Recurse -File -Filter '*.vue' | ForEach-Object FullName
  yuc check @views --root "$root/src" --metadata "$env:PIXEL_JOURNEY_ROOT/metadata/yuri-ui.json"
  if ($LASTEXITCODE) { throw 'YUC 视图检查失败。' }
  yuc types --metadata "$env:PIXEL_JOURNEY_ROOT/metadata/yuri-ui.json"
  if ($LASTEXITCODE) { throw 'CLion 补全声明生成失败。' }
  & "$PSScriptRoot/build.ps1" -Verify -Jobs $Jobs
} finally {
  Pop-Location
  $env:PIXEL_JOURNEY_ROOT = $savedSdk
  $env:YURI_MUSIC_TEST_PROFILE = $savedProfile
}
