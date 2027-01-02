# Yuri Music

使用 YUC 编译 Vue 单文件组件的原生音乐播放器。构建时生成 C++23 模块，发行包直接运行原生界面。

![深色首页与播放栏，使用演示曲目](docs/screens/home-full.png)

## 运行

解压发行包，在可写目录中双击 `yuri-music.exe`。本机已构建的入口为 [output/yuri-music.exe](output/yuri-music.exe)。从终端启动时请将工作目录设为程序目录。数据库 `yuri-music.db` 和音频缓存 `cache/` 仍按原版习惯保存在工作目录。

```powershell
Start-Process -FilePath "$PWD/output/yuri-music.exe" -WorkingDirectory "$PWD/output"
```

如果更新时播放器仍在运行，当前进程会继续使用原来的版本。正常退出并重新打开同一路径即可启用新版，原有账号、历史和缓存保留。

沿用原工作目录启动时，程序读取已有的数据库。首次在空目录运行时为访客状态。点击左上角头像或“账号与设置”扫码登录 QQ 音乐。登录凭据保存在本机 SQLite 中，分享程序时请使用脚本生成的干净发行包。应用不会主动迁移其他目录中的登录态。播放权限、音质和数据可见性由当前 QQ 音乐账号和服务端决定。

启动恢复登录、扫码登录或点击“同步账号”时，程序会检查该账号上次成功续期的时间。首次使用或已满 24 小时会自动刷新 Token。24 小时内重复打开只验证登录状态。续期失败时会继续尝试原凭据，下次登录或同步可以重试。程序持续运行期间不会在零点自动续期。

| 入口 | 行为 |
| --- | --- |
| 首页 | 日落和黑胶两张卡片分别进入每日推荐、推荐歌曲，下方显示最近五首歌 |
| 每日推荐 | 读取 QQ 音乐每日推荐，跨日重新进入时换一批 |
| 推荐歌曲 | 默认显示 QQ 音乐的雷达推荐。顶部可切换到刷歌。两个模式分别记住浏览位置，切换时继续播放原队列 |
| 我喜欢 | 在歌曲行、底栏和推荐页点击爱心添加或移除。各处状态联动，支持翻页、播放和插播 |
| 最近播放 | 开始播放后按歌曲 MID 记录，重听置顶，每个账号最多 500 首，访客单独计数。详情按需加载，离线时可能只显示 MID，联网后可刷新列表重试 |
| 收藏的专辑 | 读取专辑收藏，点开查看曲目并播放，支持从曲目页返回 |
| 播放详情 | 点击底栏左侧的封面或歌曲信息展开，保留原版封面、星轨、频谱、歌词和播放控件 |
| 主题 | 左下角切换亮暗配色并保存。深色从右上角绽放，切回浅色时沿原路收回。沉浸详情页保留原版封面配色 |
| 账号与设置 | 扫码登录、同步、退出和原生性能监测窗口 |

点击推荐页的居中封面即可播放或暂停，向左滑动听下一首，向右滑动回到上一首。上一首左侧的斜线心形是“不喜欢”，另一侧爱心是“我喜欢”。点击“不喜欢”会向 QQ 音乐提交反馈。确认成功后，这次登录期间的两种推荐会跳过这首歌，其他歌单和收藏不受影响。提交失败会保留当前歌曲，切歌后才到达的回执不会跳过新歌。

空格控制播放，左右方向键切歌，Esc 收起详情、返回专辑列表或回到首页。浏览其他页不会替换现有播放队列。在歌曲行右击，选择“下一首播放”即可插播。尚未播放时，点击底栏下一首或按右方向键开始播放队首歌曲。菜单打开后按 Esc 会优先关闭菜单。点爱心不会触发播放或展开详情。未登录时会打开登录页，写入失败会恢复原状态并提示。仅在 QQ 音乐确认后才将歌曲移出“我喜欢”，当前播放队列保持不变。未实现的搜索、浏览、电台等旧占位入口暂未放入菜单。

[浅色首页](docs/screens/light.png) · [绽放](docs/screens/theme-expand.png) · [收回](docs/screens/transition.png) · [喜欢状态](docs/screens/hearts.png) · [刷新悬停](docs/screens/refresh-hover.png) · [每日推荐](docs/screens/daily-loaded.png) · [专辑](docs/screens/albums.png) · [推荐歌曲](docs/screens/discovery.png) · [浅色推荐](docs/screens/discovery-light.png) · [刷歌](docs/screens/radio.png) · [播放详情](docs/screens/detail.png) · [窄窗](docs/screens/small-radio.png)

## 构建

主工程使用 `libs/yuri-ui` 和 `libs/qq-music-api`。在仓库根目录运行 CMake，YUC 从 `YURI_SOURCE_DIR` 定位框架。请配套使用支持生成 `main.cpp` 的 YUC 和支持 `yuri_add_views(... MAIN ...)` 的 Yuri UI。若 `libs/yuri-ui` 已联接到共享源码，初始化子模块时只需运行 `git submodule update --init libs/qq-music-api`。

发行版以 [app.vue](src/app.vue) 为入口。YUC 读取其中的 `<app lang="json">` 配置，生成 `generated/cppm/main.cpp` 和视图模块。服务按 `services` 数组顺序注册，主窗口销毁后逆序释放。自定义 [MainWindow](src/native/windows/main_window.cppm) 负责挂载根组件、标题栏和详情页。桌面歌词与性能监测由各自的原生窗口挂载。修改入口时只需编辑源文件并重新构建，生成目录无需提交。

### Windows

可直接运行原有的 `yuri-music.bat`。它在 `build/release` 下编译并输出到 `output/`。需要运行测试或生成压缩包时使用下方 PowerShell 脚本。

需要 Windows x64、支持 C++23 模块和 `import std` 的 MSVC、CMake 4、Ninja、Vulkan SDK、vcpkg 和匹配的 YUC。项目依赖 `libs/yuri-ui`、`libs/qq-music-api` 的本轮改动，详见[同步清单](docs/changes.md)。vcpkg 需有 x64 的 freetype、libpng、libjpeg-turbo、expat、curl、glaze。BASS 及 SQLite 沿用项目本地依赖。

从项目根目录执行。PowerShell 脚本会在需要时载入 Visual Studio x64 开发环境。

```powershell
# 如果更新了 YUC，在它的目录执行一次
Push-Location C:\love-yuri\yuc
.\publish-aot.bat
Pop-Location

# 发行版、离线测试分目录构建
.\scripts\build.ps1
.\scripts\build.ps1 -Verify
```

发行版在 `build-release/` 构建并复制到 `output/`。脚本还会生成 `dist/yuri-music-win-x64.zip`，只含可执行文件、DLL 和资源。验证版位于 `build-verify/`，通过 `YURI_MUSIC_VERIFY=ON` 选择测试入口。普通 CMake 构建默认关闭测试入口。

## 编写界面

| 目录 | 内容 |
| --- | --- |
| [src/pages](src/pages/) | 主窗口各页、播放详情、桌面歌词和性能监测 |
| [src/components](src/components/) | 共享组件，以及按布局、播放栏、详情和性能监测分组的组件 |
| [src/assets/styles](src/assets/styles/) | 页面样式、共享样式与动效 |
| [src/stores](src/stores/) · [src/models](src/models/) | 状态、持久化与数据模型 |
| [src/services](src/services/) · [src/utils](src/utils/) | 音频播放、封面缓存与通用工具 |
| [src/native](src/native/) | 原生窗口、控件、详情绘制与平台集成 |
| [resources](resources/) | 随可执行文件分发的图标、许可和平台资源 |

从 [app.vue](src/app.vue) 查看主布局，从 [radio.vue](src/pages/radio.vue) 修改推荐歌曲和刷歌。播放栏与音量弹层分别在 [player_bar.vue](src/components/player/player_bar.vue) 和 [transport.vue](src/components/player/transport.vue)。其余入口为 [title_bar.vue](src/components/layout/title_bar.vue)、[detail.vue](src/pages/detail.vue)、[desktop_lyrics.vue](src/pages/desktop_lyrics.vue) 和 [performance.vue](src/pages/performance.vue)。

布局、样式、插槽和事件绑定在 Vue 与 [CSS](src/assets/styles/) 中。[music.cppm](src/stores/music.cppm) 导出状态和操作。原生窗口、播放与网络逻辑、封面和频谱绘制、歌词排版等由 C++ 承担。在 CLion 中打开项目根目录，首次克隆或更新原生接口后可用下列命令刷新补全。

```powershell
yuc types --metadata libs/yuri-ui/metadata/yuri-ui.json
```

[package.json](package.json) 只指向 UI 库的 Web Types。[tsconfig.json](tsconfig.json) 和声明文件只供 CLion 补全。页面由 YUC 自行解析和校验，CMake 负责生成和编译原生模块。编辑 CSS 后保存即可参与下一次增量构建。

格式化使用 CLion 的 Reformat Code。C++ 模块遵循各自项目的 `.clang-format`，Vue 采用 CLion 的项目样式。

### 歌曲操作

[歌曲行](src/components/song_row.vue) 通过容器的命名插槽声明右键操作。与行内爱心共用同一份曲目数据。

```vue
<template #contextmenu>
  <MenuItem @click="enqueue(props.track.mid)">下一首播放</MenuItem>
</template>
```

[深色右键菜单](docs/screens/context-menu.png) · [浅色边缘展开](docs/screens/context-menu-light.png)

[歌单页](src/pages/tracks.vue) 把视口一直铺到播放栏，分页期间保持列表高度。下例会在距末尾约 12 行时请求下一页，视口上下各额外挂载 3 行。滚轮动画的目标位置也会参与预取判断。

```vue
<LazyColumn item-height="64" overscan="3" prefetch="12" @reach-end="next_page()">
  <SongRow v-for="item in tracks" :key="item.mid" :track="item" />
</LazyColumn>
```

[浅色跨页滚动](docs/screens/scroll-light.png) · [深色列表](docs/screens/scrolled.png) · [分页失败重试](docs/screens/page-retry.png)

## 验证

在已安装 .NET 11 SDK 并发布 YUC 的机器上，执行 `.\scripts\check.ps1` 可一次验证编译器、SDK 声明、模板和原生行为。脚本默认从 PATH 内的 `publish\yuc.exe` 定位编译器源码，也可传入 `-YucRoot C:\love-yuri\yuc`。测试期间 `YURI_UI_ROOT` 指向本项目的 `libs/yuri-ui`，结束后恢复。

离线回归使用合成的静音 PCM、合成的曲目和临时数据库。`build-verify/qa/offline.log` 和同目录 PNG 用于复查交互与画面。桌面程序包含原生绘制组件，整页效果请看应用或验证程序截图。YUC 独立预览器可检查不依赖业务工厂的组件。

[改动与同步清单](docs/changes.md) · [交互内存对比](docs/memory.md) · [渲染与空闲基准](docs/benchmarks.md)

## 项目依赖

| 项目 | 用途 |
| --- | --- |
| [Yuri UI](https://github.com/love-yuri/yuri-ui) | 项目的 C++23 桌面 UI 框架，自研 2D 渲染器，渲染后端为 Direct3D 11（Windows 默认）或 Vulkan，平台层 Linux 走 Wayland、Windows 走 Win32、Android 走 NativeActivity |
| [qq-music-api](https://github.com/love-yuri/qq-music-api) | QQ 音乐 API 的 C++23 封装，负责登录、用户资料、歌单和歌曲数据访问 |
| [BASS](https://www.un4seen.com/bass.html) | 音频播放与 FLAC 支持 |
| [apple-like-waves](https://github.com/kmgcc/apple-like-waves) | 音频频谱律动算法 |

## 其他平台和桌面集成

Linux 和 Android 共用 YUC 生成的入口，构建机需要能直接运行宿主版本的 `yuc`。Android 构建会将生成的 `main` 重命名为 `yuri_main`，由 [NativeActivity 入口](android/entry.cpp) 调用。本次迁移已在 Windows x64 上验证。

- Linux 版需要原生 Wayland 会话。窗口后端的构建依赖见
  [Yuri UI 构建文档](libs/yuri-ui/README.md#快速开始)。
- Linux 托盘使用 GIO（`gio-2.0`，由 GLib 提供）。
- Android 版需要 JDK 17+ 与 Android NDK r30+，最低支持 Android 14（API 34）。
  首次构建会自动下载缺少的 Android SDK Platform 与 Build Tools，也可通过 `ANDROID_HOME`、
  `ANDROID_JAR`、`BUILD_TOOLS` 指定。优先使用 `KOTLINC` 或 `PATH` 中的 Kotlin 编译器，
  未安装时自动下载并校验 Kotlin 2.2.21，保存在 `build/` 下。

### Linux

从项目根目录运行 `./yuri-music.sh`，然后在 `output/` 中启动 `./yuri-music`。

### Android

```bash
./android/build.sh
```

首次构建会自动运行 `android/build-deps.sh`，把 FreeType、libpng、libjpeg-turbo、expat、
OpenSSL、libcurl、glaze、Vulkan Headers 与 BASS Android 库交叉编译到 `build/android-deps/`，
随后构建 `libyuri_music.so` 并打包、对齐、使用调试证书签名 APK。

- 默认只构建 `arm64-v8a`
- 产物位于 `output/android/yuri-music.apk`
- 默认显示系统状态栏，导航栏由系统管理。
- 单窗口平台自动隐藏桌面歌词与性能监测窗口入口
- 应用启动时会把 `resources/` 解包到应用私有目录，数据库与音频缓存也保存在该目录

### Waybar 托盘

在 Waybar 的 `modules-right`（或其它模块列表）中启用 `"tray"` 即可。
托盘注册成功后，关闭主窗口不会停止播放。左键双击 `yuri-music` 图标可重新打开主窗口，
右键菜单仅提供「退出」。未注册托盘时，关闭窗口会直接退出。

### Waybar 歌词

在 Waybar 的 `modules-center`（或其它模块列表）中加入 `"custom/yuri-lyrics"`，
并在配置顶层添加以下模块。将 `exec` 中的路径改成实际的绝对路径。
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

## 许可证

本项目使用 [MIT License](LICENSE)。各子模块与随附资源的使用条件见相应目录下的许可文件。
