# Yuri Music 迁移与同步清单

正式项目目录为 `C:\love-yuri\yuri-music`。应用、Vue 视图、CSS、CMake、类型与验证脚本都在这个 Git 工作区内。迁移前主仓库提交为 `a5a6dc317ae3`，当时引用的 UI 子模块为 `cf8587b82b52`。本机迁移前的源码及发行程序保存在 `C:\love-yuri\backups\yuri-music-before-yuc-20270102-1235`，不含用户数据库、缓存或音乐。

## 同步顺序

| 位置 | 基线 | 本次改动 |
| --- | --- | --- |
| `C:\love-yuri\yuc` | `f013226e17a0` | 虚拟列表预取、菜单插槽、锚定弹层、动态类过渡、原生默认插槽、记录类型和按键更新、CLion 补全及测试 |
| [libs/pixel-journey](../libs/pixel-journey/) | `8a560f5e2b10` | 原生延迟菜单与输入路由、响应式主题、条件视图、列表行复用、绘制与缓存、预览器、元数据、Types 和 Web Types |
| [libs/qq-music-api](../libs/qq-music-api/) | `d72ec6308567` | `src/discovery` 的推荐、歌曲反馈与收藏专辑，`src/playlist` 的喜欢索引、写入校验，以及 `src/qq_music_api.cppm` 的模块导出 |
| [播放器](../) | `a5a6dc317ae3` | Vue、CSS、业务模块、播放器、CMake、依赖配置、平台入口、构建和验证脚本 |

应用保留原有的两个 Git 子模块路径及远端。UI 子模块已快进到上表中的提交，后续本地改动和 QQ 接口改动留在各自的工作区。提交时先在子模块内检查改动和新增文件，再更新主仓库的两个子模块引用。YUC 编译器仍在 `C:\love-yuri\yuc` 维护，构建时使用 PATH 中发布的 `yuc.exe`。

本机 `dist/yuri-music-changes.zip` 里有 `app/` 的源码和 `patches/` 下三个独立的 Git 补丁。补丁对应表中基线，已排除本次工作前 YUC 新建项目命令及其测试的本地修改。已修改过的本机目录无需再应用一次。迁到干净的对应基线时，可从解压目录运行下列检查，检查通过后将 `--check` 删除即可应用。

```powershell
$patches = (Resolve-Path ./patches).Path
git -C C:\love-yuri\yuc apply --check "$patches/yuc.patch"
git -C ./app/libs/pixel-journey apply --check "$patches/yuri-ui.patch"
git -C ./app/libs/qq-music-api apply --check "$patches/qq-music-api.patch"
```

请先在 `app/libs` 下准备好对应提交的两份子库。YUC 执行 `publish-aot.bat` 后，运行 `Get-Command yuc` 可检查实际命中的可执行文件。本机已发布到 `C:\love-yuri\yuc\publish\yuc.exe`。

若解压目录同时包含 `app/`、`yuc/` 和 `patches/`，完成子库准备和补丁应用后，可从此目录执行 `.\app\scripts\check.ps1 -YucRoot .\yuc`。在解压目录单独运行 YUC 的 .NET 测试时，请设置 `$env:PIXEL_JOURNEY_ROOT = (Resolve-Path .\app\libs\pixel-journey).Path`，避免其默认目录搜索找到未更新的 UI 库。

## 页面与状态

- [app.vue](../src/app.vue) 组织主布局、窄窗侧栏、页面与播放栏。[title_bar.vue](../src/components/layout/title_bar.vue) 负责头像、账号和详情收起操作。底栏拆成 [player_bar.vue](../src/components/player/player_bar.vue)、[transport.vue](../src/components/player/transport.vue) 和 [quality.vue](../src/components/player/quality.vue)。音量面板使用 `Popup v-model`，关闭时自动回写并在下次打开时复用。
- [detail.vue](../src/pages/detail.vue) 声明原版详情的图层、曲目信息与控制键。窗口大小改变时由 `StageModel` 计算布局尺寸。频谱、逐字歌词、封面取色和进度条保留原生绘制与命中检测。
- [desktop_lyrics.vue](../src/pages/desktop_lyrics.vue) 通过 `LyricsSurface` 的默认插槽声明歌词工具条和菜单，窗口负责置顶、穿透、拖动与同步。[performance.vue](../src/pages/performance.vue) 以窗口 ID 为键渲染采样卡片与图表，5 Hz 更新时复用原控件。关闭窗口释放定时器与曲线历史。
- [home.vue](../src/pages/home.vue) 的日落和唱片由 [scenery.cppm](../src/native/components/scenery.cppm) 绘制。页面入场、悬停、按压在 [motion.css](../src/assets/styles/motion.css)。深色从右上角内收 4 个逻辑像素的圆心展开，亮色反向收回。全程 720 毫秒，反向时从当前半径继续。遵从减少动效设置，过渡结束释放快照。主题保存在 SQLite，播放详情沿用沉浸式深色配色。
- [主窗口](../src/native/windows/main_window.cppm) 使用全局主题、动画和窗口事件连接。[app.vue](../src/app.vue) 声明窗口和服务，YUC 生成的 `generated/cppm/main.cpp` 依次注册 `ArtworkCache`、`StageModel`、`MonitorModel` 和 `Library`，窗口释放后逆序移除。异步请求同 `AsyncLifetime` 绑定，`Scope` 管理订阅，账号切换和重试时丢弃过期结果。封面请求按标识与尺寸复用。
- [library.cppm](../src/stores/library.cppm) 管理页面、数据源与页面提示，[music.cppm](../src/stores/music.cppm) 是 Vue 的只读属性和操作入口。浏览数据与实际播放队列各自持有源，打开另一个列表不会中断播放。列表加载、队尾续播和刷歌预取共用分页请求。
- [最近播放](../src/stores/history.cppm) 在播放成功后写入账号、歌曲 MID、时间和排序序号。重听置顶，单账号上限 500 首，访客独立。[播放源](../src/services/player/source.cppm) 按 MID 请求详情，首页加载 5 首，列表每次再加载 10 首，按原顺序显示。详情不可用时保留 MID，刷新列表可重试。前进和回退复用歌单下标，插播保留自己的曲目。
- [账号存储](../src/stores/user_profile_store.cppm) 在启动恢复登录、扫码和同步账号时检查续期时间。同一账号成功后 24 小时内跳过续期，重启和重新扫码沿用该时间。失败时继续校验原凭据，退出或换号后丢弃迟到的响应。主动退出后重启不会自动登录更早的账号。
- [数据库](../libs/sqlite.cppm) 初始化时只创建缺失的表、索引和触发器。账号表的 `refreshed_at` 记录上次成功续期时间，历史表仅保留 `seq`、`owner`、`mid` 和 `played_at`。旧库结构需单独处理。

## 推荐歌曲与刷歌

[推荐页](../src/pages/radio.vue) 和 [样式](../src/assets/styles/radio.css) 共用居中封面、切换条与控制区。首页和侧栏都默认打开推荐歌曲。`mix` 是雷达推荐，`radio` 是刷歌。切换模式仅变更预览来源，两个来源各自保存游标和选中位置。播放按钮同时判断歌曲与当前队列，避免两边恰好推荐同一首时误显示暂停。

封面用 `@click`、`@previous` 和 `@next` 绑定操作。上一首左侧是“不喜欢”，最右侧仍是收藏。提交时按账号会话和 MID 去重，成功才过滤两种推荐。插播、普通歌单和喜欢列表保持原样。只有原队列还在播放这首歌时才自动推进。手动切歌、切换账号、重复点击与服务端失败都有离线回归。

[深色推荐](screens/discovery.png) · [浅色推荐](screens/discovery-light.png) · [刷歌](screens/radio.png) · [窄窗](screens/small-radio.png) · [音量](screens/volume.png) · [桌面歌词](screens/desktop-lyrics.png) · [监测窗口](screens/performance.png)

## 列表布局与连续翻页

- [歌单](../src/pages/tracks.vue) 和 [专辑](../src/pages/albums.vue) 移除了标题下的横线。可滚动区域延伸至播放栏上沿，保留播放栏自己的分隔线。追加数据时不再插入底部加载提示。失败时可以在原副标题位置点击重试，已有内容和滚动位置保留。
- [LazyColumn](../libs/pixel-journey/src/ui/dsl/list.cppm) 用 `prefetch` 指定提前请求的行数，用 `overscan` 单独设置视口两侧额外挂载的行数。歌单提前 12 行，专辑提前 8 行，均约为 768 个逻辑像素。默认值 0 保留末行进入视口时触发的行为。新属性已接入 YUC 语义检查、IR、C++、预览和类型补全。
- 滚轮动画按目标位置提早请求。短页返回后如果仍在阈值内，继续补页。离开范围或销毁页面时取消尚未发出的请求。列表按稳定键复用内容相同的行，追加到挂载范围外时跳过索引重建。拖动滑块时收到数据，下一次移动从当前指针和歌曲位置继续。
- [原生交互回归](../libs/pixel-journey/test/mouse_dispatch_test.cppm) 模拟每 64 毫秒滚动 80 像素，每页 5 行、延迟 192 毫秒。追加 10 页后，176 帧的滚动位置与预先载入全部内容完全一致。[应用回归](../tests/verify.cpp) 检查普通窗口与窄窗下的列表边界，并逐像素比对追加 50 首前后的可见歌曲区域，排除长度会变化的滚动条。
- [浅色跨页滚动](screens/scroll-light.png) · [深色列表](screens/scrolled.png) · [分页失败重试](screens/page-retry.png)

### 翻页对照

以本次调整前后的两份 YUC 播放器源码构建离屏测试程序。在隔离副本中将推荐页的网络响应替换为本地曲目，保留 Vue 绑定、播放列表通知、滚轮输入和原生绘制。1080 × 740 窗口，每次 40 组滚轮输入，每组间隔 64 毫秒。按 16 毫秒步进，模拟响应延迟 192 毫秒。每种设置交替运行 6 次，每次采集 200 帧，各次的滚动轨迹一致。

| 每页曲目 | 输入的距离 | 调整前实际距离 | 调整后实际距离 | 列表高度变化次数 | 追加帧耗时中位数 |
| --- | ---: | ---: | ---: | ---: | ---: |
| 5 首，初始 25 首 | 3200 px | 2097 px | 3200 px | 8 → 0 | 1.47 → 0.24 ms |
| 50 首，初始 50 首 | 6400 px | 5777 px | 6400 px | 2 → 0 | 1.39 → 0.27 ms |

旧版在临近页尾时将滚动目标限制在已有内容内，加载提示还让视口在 489 和 463 像素之间切换。新版两组的视口高度均保持 516 像素。表中耗时仅统计收到新一页的帧，从获取离屏目标到提交绘制，包含数据追加与布局。合成数据使用封面占位图，未计入真实网络、封面下载和显示器呈现。若滚动速度持续超过服务端返回速度，读完预取内容后仍需等待。

## 歌曲右键菜单

[歌曲行](../src/components/song_row.vue) 末尾只保留爱心。左键单击歌曲行播放选中的曲目，右键选择“下一首播放”调用 `enqueue(props.track.mid)`。首页最近播放和各歌单使用同一组件。选择插播不打断当前曲目，空闲时也只入队。点击底栏下一首或按右方向键即可播放队首歌曲，插播结束后回到原播放源。播放详情和底栏的切歌控件沿用原行为。

- 容器内的 `<template #contextmenu>` 和 `<template v-slot:contextmenu>` 等价。标题可以写静态文本或插值，`MenuItem` 只接受无修饰符的 `@click`。分组可在两项间放置 `<MenuSeparator />`。行数据通过既有事件作用域传入，不需要维护全局选中行、鼠标坐标或弹层开关。
- YUC 将菜单写入独立的 `contextMenu` 字段。原生编译与预览使用同一个 `dsl::LazyMenu`。按右键时创建菜单项，未打开的行只保留工厂。重复打开时复用浮层和未变化的标题布局，回调取本次数据。锚点卸载时由窗口释放浮层。
- 菜单跟随亮暗主题，从指针处展开，右侧或下方空间不足时自动翻转。入场持续 125 毫秒，遵循减少动态效果设置。右击另一行直接切换目标。外部单击、失焦、滚动列表或 Esc 收起菜单。关闭菜单的鼠标按下和 Esc 松开都不会误触下层快捷操作。

从发行包解压出独立副本，使用临时访客数据库、200 条演示记录和本地静音文件，通过 Windows 窗口消息打开最近播放。连续 24 次右击并按 Esc 取消，历史顺序未变。右击第三行并选择插播，按右方向键后第三行曲目成为最新播放记录。此轮隐藏窗口的工作集从 68.00 MiB 变为 68.62 MiB，私有提交量从 62.61 MiB 变为 62.90 MiB。该采样只覆盖这次操作，显示窗口和加载真实封面的内存开销需另测。

[深色插播](screens/context-menu.png) · [浅色右侧翻转](screens/context-menu-light.png) · [窄窗列表](screens/small.png)

## 爱心、刷新与内存

- [song_row.vue](../src/components/song_row.vue)、[player_bar.vue](../src/components/player/player_bar.vue) 和 [radio.vue](../src/pages/radio.vue) 使用同一个 `FavoriteButton`。`:mid` 与 `@click` 在 Vue 绑定，`FavoriteSongs` 在 [favorites.cppm](../src/stores/favorites.cppm) 统一维护当前账号的 MID 与数字 ID 索引。挂载控件订阅变更，切换账号后丢弃上一账号的回调。新接口可在 TypeScript 中补全。
- 爱心点击会立即更新，等待返回时拦截同曲的重复点击。列表仅在服务端确认后删除相应行，并调整翻页偏移。正在播放的队列继续持有原始数据源。旧历史记录只有 MID 时，在用户实际操作时补查数字 ID。读取索引失败或写入被拒绝时撤销界面改动并提示。
- 歌单与专辑页共用 `RefreshButton`。36 × 36 的命中区中绘制直径 34 的悬停背景，配色随主题变化。请求中旋转，忙碌时忽略重复点击。控件实现在 [widgets.cppm](../src/native/components/widgets.cppm)。[深色悬停](screens/refresh-hover.png) · [浅色悬停](screens/refresh-light.png) · [收藏联动](screens/hearts.png)
- UI 库的圆形图片遮罩实现覆盖 DX11、Vulkan 与 GLES，Windows 上已分别运行 Direct3D 11 和 Vulkan，各通过 31 项图形测试，GLES 未在设备上实测。DX11 的 `ui::snapshot` 可以直接把离屏颜色纹理交给下一帧使用。其他后端可退回单层 RGBA 快照，`ui::capture` 仍提供 CPU 可读像素。更新内嵌着色器时，在 UI 库目录运行 `python script/build_dx11_shaders.py` 与 `python script/build_shaders.py`。
- 九切片阴影、全屏首层淡入、封面缓存和内存复测见[内存报告](memory.md)。构建脚本先从干净产物压缩发行包。若当前应用正在运行，脚本把旧 EXE 保留在 `build-release/previous-*.exe`，将新版放回原路径，已打开的会话继续使用旧程序。

## YUC 语法和生成物

| 写法 | 行为 |
| --- | --- |
| `import '../assets/styles/shared.css'` | 在组件脚本里导入共享样式，应用于当前组件 |
| `<style scoped src="../assets/styles/home.css" />` | 引用外部样式块，按声明顺序覆盖 |
| `@import "./motion.css";` | 支持相对当前 CSS 的递归导入，也可用 `url(...)`。循环和缺失文件有诊断 |
| `@media (prefers-color-scheme: dark)` | 读取应用主题，支持 light / dark 下单类选择器的前景色、背景色 |
| `dark:text-*` 和 `dark:bg-*` | 颜色随 `Theme::dark` 切换，支持十六进制任意值 |
| `<Layers>`、`pointer-events-none`、`title` | 叠放子视图，装饰层可透传点击，控件可提供悬停说明 |
| `<LazyColumn item-height="64" overscan="3" prefetch="12" @reach-end="next_page()">` | 按可见范围实例化固定行高的带键 `v-for`，带少量预渲染行。列表组件的 `:key` 可在切换来源时重置滚动状态 |
| `const ui::Property<T>& tracks()` | 零参属性函数在挂载时绑定，声明为 `ReadonlyRef<T>`，可写引用为 `Ref<T>`。模板自动解包，脚本用 `.value` |
| `import type { Track } from '@app/music.library'` | `defineProps<{ track: Track }>()` 可以传入只读结构体，虚拟列表仅为挂载行持有参数快照 |
| `<Popup v-model="open" placement="top" gap="8">` | 锚定父容器，外部点击、失焦或 Esc 关闭 |
| `:class="{ shifted: route == 'radio' }"` | 增量更新变换、透明度或亮度，保留过渡与减少动效设置 |
| `<WindowCard v-for="row in windows" :key="row.id" :item="row" />` | 普通列表整行传入单一原生记录 prop 时，数据变更仅通知对应主键的绑定 |
| `ui::dsl::Create content` | 作为原生工厂的最后一个参数，接收模板中的单根默认插槽 |
| `ui::dsl::Create` 工厂 | 动态输入用 `Expression<std::string>`、`Expression<bool>`、`Expression<double>`，末尾的 `std::function<void()> onXxx` 映射到 `@xxx` |

CSS 在编译时解析，间接依赖进入构建缓存、watch 和 CMake 依赖文件。运行时无 JS 解释和 CSS 解析。YUC 接受自己的 Vue、CSS、Tailwind 子集，完整语法示例见 YUC 仓库 `README.md`。带应用自定义绘制工厂的页面需要编译进程序查看。

`yuc types` 从 C++ 模块与 UI 元数据生成 CLion 所需的声明。`package.json` 只保留项目标识和 Web Types 路径，`tsconfig.json` 为编辑器映射模块。编译和模板检查直接使用 YUC。本轮 Vue 使用 CLion 项目样式，C++ 模块用 CLion 随附的 clang-format 读取各项目的 `.clang-format`，格式化与 YUC 编译相互独立。

## QQ 音乐与测试边界

| 入口 | 数据与验证 |
| --- | --- |
| 每日推荐 | 沿用 `radio::get_daily_recommend`，本机测试读取 30 首元数据，跨日重新进入时刷新 |
| 推荐歌曲 | 对应雷达推荐的歌曲，`discovery::radar` 调用 `TrackRelationServer.GetRadarSong`，两页从 5 首增至 10 首。[接口参考](https://github.com/L-1124/QQMusicApi/blob/main/qqmusic_api/modules/recommend.py) |
| 不喜欢 | `discovery::dislike_song` 单独提交歌曲 ID。外层状态、子请求状态与业务 `Retcode` 均为零才视为成功。[反馈字段参考](https://github.com/yakult-green-tea/qq-music-api/blob/main/src/services/recommend/blacklistWrites.ts) |
| 刷歌 | 沿用 `radio::get_guess_you_like`，已验证歌曲标识与标题。点击、左右滑动、键盘和暂停恢复用离线音源回归 |
| 我喜欢 | `get_favorite_index` 分页读取账号的喜欢索引，收藏页从 50 首增加到 100 首，两页每一行的爱心均与索引一致。`set_favorite` 使用 `PlaylistDetailWrite.AddSonglist` 和 `DelSonglist`，检查网关、请求及业务三层状态。[写入字段参考](https://github.com/Hollowden/Personal-Kanade/blob/main/docs/qqmusic-api.md) |
| 我收藏的专辑 | `discovery::saved_albums` 调用 `AlbumFavRead.CgiGetAlbumFavInfo`，读取 5 张专辑。[接口参考](https://github.com/L-1124/QQMusicApi/blob/main/qqmusic_api/modules/user.py) |
| 专辑曲目 | `discovery::album_tracks` 调用 `AlbumSongList.GetAlbumSongList`，其中一张专辑的接口返回 10 首。[接口参考](https://github.com/L-1124/QQMusicApi/blob/main/qqmusic_api/modules/album.py) |

这些数量是一次实测的结果，随时间和账号而变。接口的请求、响应适配、状态码和翻页游标在 [qq-music-api](../libs/qq-music-api/src/discovery/) 内，应用只处理列表展示、去重和交互。

本次 YUC 回归通过 39 项，4 组原生测试通过。应用离线回归连续通过 8 轮，每轮 186 项检查，使用合成曲目和 30 秒静音 PCM，验证原生解码、进度、暂停、切歌、队列、历史、导航、主题及窄窗。200 行列表在首次右击前没有创建菜单控件。UI 库的 90 项输入用例还覆盖单个锚点反复开关 64 次、刷新动态回调、边缘翻转和失焦关闭。内存与渲染基准文档保留之前专项测量的结果。[爱心回归](../tests/favorite_fixture.hpp) 只替换网络读写，验证连点、跨入口同步、失败回滚、待确认删除、账号变更和队列隔离。本轮“不喜欢”只用模拟接口测试，未向真实账号写入。此前迁移时另用只读方式连接原版数据库，验证登录状态、二维码获取与取消轮询、推荐、收藏和封面解码。没有代用户扫码、改动收藏或下载受保护歌曲。在线音频、付费权限及同步歌词未做真实收听验证。截图使用演示数据。
