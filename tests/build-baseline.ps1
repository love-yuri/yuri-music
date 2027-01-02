# 在独立目录里替换入口，禁用旧版没有读取者的重复所有权注册。旧版的资源、UI、音频、QQ 音乐库都使用原来的源码。
param([Parameter(Mandatory)][string] $Original)
$ErrorActionPreference = "Stop"
$from = (Resolve-Path -LiteralPath $Original).Path
$root = (Resolve-Path -LiteralPath "$PSScriptRoot/..").Path
$copy = Join-Path $root "build-baseline-src"
$build = Join-Path $root "build-baseline"
$null = New-Item -ItemType Directory -Path $copy -Force
# 基线使用原工程自己的 CMake 和配套源码，兼容改名前的历史快照。
$ui = if (Test-Path -LiteralPath "$from/libs/yuri-ui") { 'libs/yuri-ui' } else { 'libs/pixel-journey' }
foreach ($part in 'CMakeLists.txt','src','cmake','resources','libs/bass24','libs/sqlite3','libs/bass24.cppm','libs/sqlite.cppm',
  "$ui/CMakeLists.txt","$ui/src","$ui/cmake","$ui/examples","$ui/test","$ui/script",
  'libs/qq-music-api/CMakeLists.txt','libs/qq-music-api/src') {
  if ($part -eq "$ui/examples" -and !(Test-Path -LiteralPath "$from/$part")) { continue }
  $target = Join-Path $copy $part
  $parent = Split-Path -Parent $target
  $null = New-Item -ItemType Directory -Path $parent -Force
  Copy-Item -LiteralPath "$from/$part" -Destination $parent -Force -Recurse
}
Copy-Item -LiteralPath "$PSScriptRoot/baseline.cpp" -Destination "$copy/src/main.cpp" -Force
Copy-Item -LiteralPath "$PSScriptRoot/silence.hpp","$PSScriptRoot/render_bench.hpp" -Destination "$copy/src/" -Force
# 旧窗口同时把子控件的所有权交给了全局容器，退出时会重复析构。
# 只在副本去掉这一行，避免基准进程退出时报 0xc0000374，不改渲染路径。
$window = Join-Path $copy "src/views/main_window.cppm"
$source = [IO.File]::ReadAllText($window)
[IO.File]::WriteAllText($window, $source.Replace("injector->add_singleton(player_bar_);", ""))
cmake -S $copy -B $build -G Ninja -DCMAKE_BUILD_TYPE=Release -U "CMAKE_CXX_FLAGS*"
if ($LASTEXITCODE) { exit $LASTEXITCODE }
cmake --build $build --target yuri-music -j 8
exit $LASTEXITCODE
