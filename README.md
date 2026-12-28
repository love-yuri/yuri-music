# yuri-music

一个使用 C++23 构建的桌面音乐客户端，界面基于
[Pixel Journey](https://github.com/love-yuri/pixel-journey)，通过
[qq-music-api](https://github.com/love-yuri/qq-music-api) 访问 QQ 音乐数据，并使用 BASS
提供音频播放能力。

## 功能

- 首页、浏览、搜索、音乐库、收藏和最近播放页面
- 渲染性能监测窗口：在设置页打开，实时显示各窗口帧率、帧耗时、CPU/GPU 占用和空闲帧
- QQ 音乐账号登录与数据访问
- 歌曲播放控制
- 桌面歌词：独立的透明置顶窗口，随播放显示当前这一行歌词
- 通知：登录状态、音源加载等提示出现在当前活跃窗口的右上角，4 秒后自动消失
- Windows、Linux Wayland 与 Android 14+ 平台支持
- Linux 托盘：关闭主窗口后继续播放，托盘菜单仅提供「退出」
- Waybar 歌词：在状态栏显示当前播放的 QQ 音乐歌词
- Android 版单窗口运行，方向跟随系统（默认竖屏，可旋转横屏），支持触摸与鼠标输入（点击、滑块拖动、单指垂直滑动或双指滚动）

## 项目依赖

| 项目 | 用途 |
| --- | --- |
| [Pixel Journey](https://github.com/love-yuri/pixel-journey) | 项目的 C++23 桌面 UI 框架，自研 2D 渲染器，渲染后端为 Direct3D 11（Windows 默认）或 Vulkan，平台层 Linux 走 Wayland、Windows 走 Win32、Android 走 NativeActivity |
| [qq-music-api](https://github.com/love-yuri/qq-music-api) | QQ 音乐 API 的 C++23 封装，负责登录、用户资料、歌单和歌曲数据访问 |
| [BASS](https://www.un4seen.com/bass.html) | 音频播放与 FLAC 支持 |
| [apple-like-waves](https://github.com/kmgcc/apple-like-waves) | 音频频谱律动算法 |


## 环境要求

- CMake 4.0+
- Ninja
- 支持 C++23 Modules 的编译器
  - Clang 19+
  - MSVC 19.38+
  - GCC 15+
- Linux 版需要原生 Wayland 会话。窗口后端的构建依赖见
  [Pixel Journey 构建文档](libs/pixel-journey/README.md#快速开始)。
- Linux 托盘使用 GIO（`gio-2.0`，由 GLib 提供）。
- Android 版需要 JDK 17+ 与 Android NDK r30+，最低支持 Android 14（API 34）。
  首次构建会自动下载缺少的 Android SDK Platform 与 Build Tools，也可通过 `ANDROID_HOME`、
  `ANDROID_JAR`、`BUILD_TOOLS` 指定。优先使用 `KOTLINC` 或 `PATH` 中的 Kotlin 编译器，
  未安装时自动下载并校验 Kotlin 2.2.21，保存在 `build/` 下。

## 构建与运行

```bash
git clone --recursive git@github.com:love-yuri/yuri-music.git
cd yuri-music

cmake -S . -B build -G Ninja
cmake --build build
```

运行程序：

```bash
# Linux
./build/yuri-music

# Windows
./build/yuri-music.exe
```

一键 Release 编译（需先安装上述依赖）：

Linux（使用 `clang++`）：

```bash
./yuri-music.sh
```

Windows（需安装 Visual Studio C++ 桌面开发工具）：

```bat
yuri-music.bat
```

两个脚本都使用 `build/release` 作为独立构建目录，将可执行文件、运行时库、
`resources/` 和 `script/` 输出到项目根目录的 `output/`。
编译后进入 `output/`，Linux 运行 `./yuri-music`，Windows 运行 `yuri-music.exe`。
Windows 脚本会自动加载 x64 MSVC 环境。
Windows Release 程序启动时不显示控制台窗口，Debug 构建保留控制台输出。

### Android

```bash
./android/build.sh
```

首次构建会自动运行 `android/build-deps.sh`，把 FreeType、libpng、libjpeg-turbo、expat、
OpenSSL、libcurl、glaze、Vulkan Headers 与 BASS Android 库交叉编译到 `build/android-deps/`，
随后构建 `libyuri_music.so` 并打包、对齐、使用调试证书签名 APK。

- 默认只构建 `arm64-v8a`
- 产物位于 `output/android/yuri-music.apk`
- 默认显示系统状态栏。在应用入口使用 `Application::init({ .hide_status_bar = true })` 可隐藏状态栏，导航栏仍由系统管理。
- 单窗口平台自动隐藏桌面歌词与性能监测窗口入口
- 应用启动时会把 `resources/` 解包到应用私有目录，数据库与音频缓存也保存在该目录

### Waybar 托盘

在 Waybar 的 `modules-right`（或其它模块列表）中启用 `"tray"` 即可。
托盘注册成功后，关闭主窗口不会停止播放。左键双击 `yuri-music` 图标可重新打开主窗口，
右键菜单仅提供「退出」。未注册托盘时，关闭窗口会直接退出。

### Waybar 歌词

在 Waybar 的 `modules-center`（或其它模块列表）中加入 `"custom/yuri-lyrics"`，
并在配置顶层添加以下模块。将 `exec` 中的路径改成实际的绝对路径；
`yuri-music-waybar` 随应用一起构建，位于 `build/` 或一键编译的 `output/` 中。

```jsonc
"custom/yuri-lyrics": {
  "exec": "/绝对路径/yuri-music-waybar",
  "interval": 1,
  "format": "{text}",
  "max-length": 48,
  "escape": true,
  "hide-empty-text": true,
  "tooltip": false
}
```

重新加载 Waybar 后，播放有时间轴歌词的歌曲即可显示当前行。暂停时保留当前行，
拖动进度或切歌后会更新，窗口隐藏到托盘时也会继续同步。没有歌词、停止播放或应用退出时模块隐藏。
歌词由 QQ 音乐单独提供，即使使用本地音频缓存，获取歌词仍需要网络。

### 桌面歌词

点击播放栏右侧的「词」按钮打开或隐藏桌面歌词。歌词显示在一个独立的透明置顶窗口中，
不占用任务栏和 Alt+Tab，关闭主窗口时一并关闭。

- 拖动歌词可以移动窗口
- 右键菜单可以增大字号、减小字号或隐藏歌词，鼠标滚轮同样可以调整字号
- 歌词过长时自动缩小字号，仍放不下时以省略号结尾
- 暂停时保留当前行，切歌后自动加载新歌词

桌面歌词窗口是带透明样式的框架 `Window`：帧缓冲按预乘 Alpha 与桌面合成，Windows 上使用框架默认的
Direct3D 11 后端（Vulkan 后端在 Windows 上拿不到预乘合成）。拖动由系统接管，窗口位置由系统或合成器管理。
窗口只按需重绘，歌词不变时不会主动产生帧。

## 项目结构

```text
src/          应用源码与 C++ 模块
resources/    SVG 等运行时资源
libs/         项目绑定与 Git 子模块
cmake/        平台和依赖配置
android/      Android 清单、资源、交叉编译依赖与 APK 打包脚本
docs/         项目文档
```

## 许可证

本项目使用 [MIT License](LICENSE)。
