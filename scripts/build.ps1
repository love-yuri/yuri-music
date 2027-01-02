# 发行版与验证入口使用不同的构建目录，打包时只复制程序、依赖 DLL 和前端资源。
[CmdletBinding()]
param(
  [switch] $Verify,
  [ValidateRange(1, 64)] [int] $Jobs = 8
)
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path -LiteralPath "$PSScriptRoot/..").Path
if (-not (Get-Command cl.exe -ErrorAction SilentlyContinue)) {
  $locator = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio/Installer/vswhere.exe'
  $vs = & $locator -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
  if (-not $vs) { throw '未找到 Visual Studio 的 x64 C++ 开发工具。' }
  Import-Module "$vs/Common7/Tools/Microsoft.VisualStudio.DevShell.dll"
  Enter-VsDevShell -VsInstallPath $vs -SkipAutomaticLocation -DevCmdArguments '-arch=x64 -host_arch=x64 -no_logo'
}
$yuc = (Get-Command yuc.exe -CommandType Application | Select-Object -First 1).Source
$config = if ($Verify) { 'ON' } else { 'OFF' }
$build = Join-Path $root $(if ($Verify) { 'build-verify' } else { 'build-release' })
cmake -S $root -B $build -G Ninja -DCMAKE_BUILD_TYPE=Release "-DYUC_EXECUTABLE=$yuc" "-DYURI_MUSIC_VERIFY=$config"
if ($LASTEXITCODE) { throw '配置 CMake 失败。' }

if ($Verify) {
  cmake --build $build --target yuri-music mouse_dispatch_test graphics_test title_bar_test -j $Jobs
  if ($LASTEXITCODE) { throw '编译验证目标失败。' }
  ctest --test-dir $build --output-on-failure
  if ($LASTEXITCODE) { throw '原生验证未通过，请查看 build-verify/qa/offline.log。' }
  return
}

cmake --build $build --target yuri-music -j $Jobs
if ($LASTEXITCODE) { throw '编译发行版失败。' }
$out = (New-Item -ItemType Directory -Path "$root/output" -Force).FullName
$files = @("$build/yuri-music.exe", "$root/resources") + @(Get-ChildItem -LiteralPath $build -File -Filter '*.dll' | ForEach-Object FullName)
# output/ 可能已被用户运行过，只从构建产物和资源目录取文件。
$dist = (New-Item -ItemType Directory -Path "$root/dist" -Force).FullName
Compress-Archive -LiteralPath $files -DestinationPath "$dist/yuri-music-win-x64.zip" -Force
# DLL 和资源逐项更新，避免重写完全相同且可能仍由运行中的播放器占用的文件。
foreach ($dll in Get-ChildItem -LiteralPath $build -File -Filter '*.dll') {
  $dest = Join-Path $out $dll.Name
  if ((Test-Path -LiteralPath $dest -PathType Leaf) -and
      (Get-FileHash -LiteralPath $dest).Hash -eq (Get-FileHash -LiteralPath $dll.FullName).Hash) { continue }
  Copy-Item -LiteralPath $dll.FullName -Destination $dest -Force
}
Copy-Item -LiteralPath "$root/resources" -Destination $out -Force -Recurse

$app = Join-Path $out 'yuri-music.exe'
$running = Get-Process -Name 'yuri-music' -ErrorAction SilentlyContinue | Where-Object { $_.Path -eq $app }
if ($running -and (Get-FileHash -LiteralPath $app).Hash -ne (Get-FileHash -LiteralPath "$build/yuri-music.exe").Hash) {
  # 保留当前会话，不触碰数据库。先准备好新版，再在同一卷移动旧程序，失败时还原。
  $token = [Guid]::NewGuid().ToString('N')
  $staged = Join-Path $build "update-$token.exe"
  $backup = Join-Path $build "previous-$token.exe"
  Copy-Item -LiteralPath "$build/yuri-music.exe" -Destination $staged
  Move-Item -LiteralPath $app -Destination $backup
  try {
    Move-Item -LiteralPath $staged -Destination $app
  } catch {
    if (-not (Test-Path -LiteralPath $app)) { Move-Item -LiteralPath $backup -Destination $app }
    throw
  }
  Write-Output "已保留正在运行的旧程序 $backup，重新启动播放器即可切换版本。"
} elseif (-not $running) {
  Copy-Item -LiteralPath "$build/yuri-music.exe" -Destination $app -Force
}
Write-Output "已生成 $app 和 $dist/yuri-music-win-x64.zip"
