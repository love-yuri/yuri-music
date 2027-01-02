export module lyrics_window;

import std;
import music.desktop;
import music.library;
import yuri.views.pages.desktop_lyrics;
import models;
import player;
import qq_music_api;
import yuri.core;
import yuri.graphics;
import yuri.platform;
import yuri.ui;
#ifdef _WIN32
import win32;
import :topmost;
#endif

using namespace yuri;
using namespace graphics;
using namespace ui;
using namespace ui::layout;
using namespace ui::render;
using qqmusic_api::song::LrcLine;

constexpr std::string_view kWindowTitle = "桌面歌词"; // 窗口标题和空闲时的占位文字
constexpr float kDefaultFontSize = 26.f;              // 默认字号
constexpr float kMinFontSize = 24.f;                  // 最小字号
constexpr float kMaxFontSize = 72.f;                  // 最大字号
constexpr std::uint64_t kSyncIntervalMs = 16;         // 播放时的进度采样间隔
constexpr std::uint64_t kPausedIntervalMs = 100;      // 暂停时仅检查是否发生跳转
constexpr std::uint32_t kCanvasWidth = 1120;          // 合成器管理位置时为左右展开预留的宽度
constexpr WindowHints kWindowHints {
  .decorated = false,
  .resizable = false,
  .floating = true,
  .transparent = true,
  .focus_on_show = false,
  .tool_window = true,
}; // 桌面歌词窗口的原生样式

/** 透明置顶的桌面歌词窗口。 */
export class LyricsWindow final : public Window, public ui::runtime::AsyncLifetime {
public:
  /** 创建初始隐藏的桌面歌词窗口。 */
  LyricsWindow();

  /** 停止进度同步任务。 */
  ~LyricsWindow() override;

  /** 切换桌面歌词的显示状态，返回切换后是否可见。 */
  bool toggle();

  /**
   * 窗口获得焦点后支持键盘控制播放。
   * @param key 按键
   * @param modifiers 修饰键
   */
  void on_key_release(platform::Key key, platform::Modifiers modifiers) override;

  /** 上一帧显示后，让原生窗口的输入区域跟上画面里的歌词、面板和菜单。 */
  void on_frame_presented() override;

  Signal<bool> visibility_changed; // 显示状态变化事件

private:
  /**
   * 切歌后更新歌曲信息并加载歌词。
   * @param song 播放器报告的歌曲
   */
  void on_song_changed(const std::shared_ptr<const SongInfo> &song);

  /**
   * 播放状态变化后重新同步歌词和定时器。
   * @param state 播放器报告的状态
   */
  void on_state_changed(player::PlaybackState state);

  /**
   * 在后台加载歌曲歌词。
   * @param mid 正在播放的歌曲标识
   */
  runtime::DetachedTask load_lyrics(std::string mid);

  /** 按播放进度刷新当前这一行歌词。 */
  void sync_position();

  /** 按显示状态和播放状态启停进度同步。 */
  void sync_ticker();

  /** 停止进度同步任务，已交给线程池的最后一次触发由存活标记挡下。 */
  void stop_ticker();

  /** 按照当前窗口中心和可用桌面宽度排版。 */
  void update_layout();

  /**
   * 跟随指针移动窗口，保留播放和绘制的事件循环。
   * @param delta 指针相对拖动锚点的偏移
   */
  void move_by(Point delta);

  /**
   * 调整歌词字号并重新排版。
   * @param delta 带符号的字号变化量
   */
  void change_font_size(float delta);

  /** 让窗口只在画了内容的地方响应指针，透明留白把点击让给下方的窗口。 */
  void update_input_region();

  LyricsPanel *panel_ = nullptr;        // 歌词和悬停操作
  float font_size_ = kDefaultFontSize;  // 用户选择的字号
  std::string text_;                    // 当前显示的整句歌词或歌曲信息
  std::optional<std::uint32_t> ticker_; // 播放时同步歌词的定时任务
  std::vector<LrcLine> lines_;          // 当前歌曲按时间排序的歌词
  std::string song_text_;               // 歌曲标题与歌手，没有歌词时显示
  std::uint64_t request_id_ = 0;        // 歌词请求序号，用于丢弃切歌后迟到的结果
  std::shared_ptr<bool> lifetime_ = std::make_shared<bool>(); // 延迟任务使用的窗口存活标记
  std::vector<platform::InputRect> input_region_; // 上次交给原生窗口的输入区域，没有变化时不再设置
  bool shown_ = false;                            // 桌面歌词是否显示
};

LyricsWindow::LyricsWindow() :
  Window(kCanvasWidth, static_cast<std::uint32_t>(kMinHeight), kWindowTitle, kWindowHints) {
  auto &audio = player::bass24_player();
  content().set_layout(new LayersLayout());
  panel_ = dynamic_cast<LyricsPanel *>(
    dsl::mount_into(content(), yuri::views::pages::desktop_lyrics::create_desktop_lyrics())
  );
  if (!panel_) throw std::logic_error("desktop_lyrics.vue 的根节点应为 LyricsSurface");
  connect<&LyricsWindow::move_by>(panel_->drag_requested);
  connect<&LyricsWindow::update_layout>(panel_->drag_finished);
  connect<&LyricsWindow::change_font_size>(panel_->font_size_requested);
  connect<&LyricsWindow::change_font_size>(music::library().lyric_size_requested);
  connect<&LyricsWindow::close>(music::library().close_lyrics);

  connect(closed, [this] {
    stop_ticker();
    lifetime_.reset();
    shown_ = false;
    visibility_changed.emit(false);
  });
  connect<&LyricsWindow::on_song_changed>(audio.song_changed);
  connect<&LyricsWindow::on_state_changed>(audio.state_changed);
  if (const auto song = audio.current_song())
    on_song_changed(song);
  else
    sync_position();
}

LyricsWindow::~LyricsWindow() {
  stop_ticker();
}

void LyricsWindow::on_key_release(const platform::Key key, const platform::Modifiers modifiers) {
  switch (key) {
    case platform::Key::Space: player::bass24_player().toggle(); break;
    case platform::Key::Left: player::playlist_player().previous(); break;
    case platform::Key::Right: player::playlist_player().next(); break;
    default: Window::on_key_release(key, modifiers);
  }
}

void LyricsWindow::on_frame_presented() {
  Window::on_frame_presented();
  update_input_region();
}

void LyricsWindow::update_input_region() {
  // 菜单显示期间整块菜单都接收指针；覆盖层的位置记在它自己的 x、y 上
  std::vector<platform::InputRect> areas;
  for (const auto *overlay : overlays()) {
    if (overlay->visible()) {
      areas.push_back(
        to_input_rect(overlay->local_bounds().make_offset(overlay->x(), overlay->y()))
      );
    }
  }
  panel_->collect_hit_areas(areas);
  // 首帧之前还没有字形坐标，先让整个窗口响应
  if (areas.empty()) {
    areas.push_back(
      { 0.f, 0.f, static_cast<float>(content_width()), static_cast<float>(content_height()) }
    );
  }
  if (areas == input_region_) return;
  input_region_ = areas;
  native_window().set_input_region(areas);
}

bool LyricsWindow::toggle() {
  shown_ = !shown_;
  if (shown_) {
    show();
  } else {
    hide();
  }
#ifdef _WIN32
  watch_lyrics_z_order(static_cast<win32::HWND>(native_window().native_handle().window), shown_);
#endif
  sync_position();
  sync_ticker();
  visibility_changed.emit(shown_);
  return shown_;
}

void LyricsWindow::on_song_changed(const std::shared_ptr<const SongInfo> &song) {
  if (!song) {
    return;
  }
  song_text_ = std::format("{} - {}", song->title, song->artist);
  load_lyrics(song->mid);
  sync_position();
}

void LyricsWindow::on_state_changed(const player::PlaybackState) {
  sync_position();
  stop_ticker();
  sync_ticker();
}

runtime::DetachedTask LyricsWindow::load_lyrics(std::string mid) {
  lines_.clear();
  const auto request = ++request_id_;
  if (mid.empty()) co_return;
  std::vector<LrcLine> lines;
  try {
    const auto text = co_await qqmusic_api::song::get_song_lyrics(std::move(mid));
    lines = qqmusic_api::song::parse_lrc(text);
  } catch (const std::exception &) {
    // 请求失败时保留歌名，切歌后再请求新歌词。
    co_return;
  }
  co_await runtime::ui_thread();
  if (!lifetime_ || request != request_id_) co_return;
  lines_ = std::move(lines);
  sync_position();
}

void LyricsWindow::sync_position() {
  if (should_close()) return;
  auto &audio = player::bass24_player();
  const auto position = static_cast<std::int64_t>(audio.position() * 1000.0);
  auto end_line = std::ranges::upper_bound(lines_, position, {}, &LrcLine::time_ms);
  // 空时间标签标记上一句的结束。保留结束时间用于填色，间隙内继续显示已唱完的歌词。
  while (end_line != lines_.begin() && std::prev(end_line)->text.empty()) {
    --end_line;
  }
  std::string_view text = song_text_.empty() ? kWindowTitle : std::string_view(song_text_);
  float progress = 0;
  if (end_line != lines_.begin()) {
    const auto &line = *std::prev(end_line);
    text = line.text;
    // 普通 LRC 只有行时间，末句用歌曲结束时间收尾，重复时间戳取最后一行。
    const auto end = end_line != lines_.end() ?
                       end_line->time_ms :
                       static_cast<std::int64_t>(audio.duration() * 1000.0);
    if (end > line.time_ms) {
      progress = std::clamp(
        static_cast<float>(position - line.time_ms) / static_cast<float>(end - line.time_ms),
        0.f,
        1.f
      );
    }
  }
  if (text_ != text) {
    text_ = text;
    update_layout();
  }
  panel_->set_progress(progress);
}

void LyricsWindow::stop_ticker() {
  if (ticker_) {
    timer::cancel(*ticker_);
    ticker_.reset();
  }
}

void LyricsWindow::sync_ticker() {
  // 显示且正在播放或暂停时持续同步歌词，暂停时拖动进度也要能换行
  const auto state = player::bass24_player().state();
  const bool ticking =
    shown_ && (state == player::PlaybackState::playing || state == player::PlaybackState::paused);
  if (!ticking) {
    stop_ticker();
    return;
  }
  if (ticker_) {
    return;
  }
  // 定时任务在后台线程触发，回到 UI 线程后才能访问窗口
  const auto interval =
    state == player::PlaybackState::paused ? kPausedIntervalMs : kSyncIntervalMs;
  ticker_ = timer::interval(interval, [this, lifetime = std::weak_ptr(lifetime_)] {
    dispatcher.post([this, lifetime] {
      if (!lifetime.expired()) {
        sync_position();
      }
    });
  });
}

void LyricsWindow::move_by(const Point delta) {
#ifdef _WIN32
  // Win32 已在左键按下时捕获鼠标。直接移动，避免系统模态拖动阻塞歌词同步和绘制。
  const auto dx = static_cast<int>(std::lround(delta.x * scale()));
  const auto dy = static_cast<int>(std::lround(delta.y * scale()));
  if (dx == 0 && dy == 0) return;
  auto &native = native_window();
  const auto [x, y, width, height] = native.native_bounds();
  native.set_position(x + dx, y + dy);
#else
  // Wayland 的窗口位置由合成器管理，移动请求会立即返回。
  begin_move();
#endif
}

void LyricsWindow::update_layout() {
#ifdef _WIN32
  const auto hwnd = static_cast<win32::HWND>(native_window().native_handle().window);
  win32::MONITORINFO monitor { sizeof(monitor) };
  win32::RECT bounds {};
  if (
    win32::GetWindowRect(hwnd, &bounds)
    && win32::GetMonitorInfoW(
      win32::MonitorFromWindow(hwnd, win32::kMonitorDefaultToNearest), &monitor
    )
  ) {
    const auto &work = monitor.rcWork;
    // 首次显示时放在工作区下方居中。之后始终以拖动后的实际中心为锚点。
    const auto cx = panel_->width() == 0 ? std::midpoint(work.left, work.right) :
                                           std::midpoint(bounds.left, bounds.right);
    const auto cy = panel_->width() == 0 ? work.bottom - (work.bottom - work.top) / 6 :
                                           std::midpoint(bounds.top, bounds.bottom);
    const auto available = Size::make(
      std::max(kMinWidth, std::floor(2.f * std::min(cx - work.left, work.right - cx) / scale())),
      std::max(kMinHeight, std::floor(2.f * std::min(cy - work.top, work.bottom - cy) / scale()))
    );
    const auto size = panel_->typeset(text_, font_size_, available);
    // 偶数物理像素保证反复扩缩没有半像素累积偏移，位置和尺寸在同一次系统调用中更新。
    const auto width = 2 * static_cast<int>(std::ceil(size.width * scale() * 0.5f));
    const auto height =
      2 * static_cast<int>(std::ceil(std::max(kMinHeight, size.height) * scale() * 0.5f));
    win32::SetWindowPos(
      hwnd,
      nullptr,
      cx - width / 2,
      cy - height / 2,
      width,
      height,
      win32::kSwpNoActivate | win32::kSwpNoZOrder
    );
    return;
  }
#endif
  // Wayland 不开放全局坐标，保持原生窗口宽度不变，只让居中的面板左右扩展。
  const auto size = panel_->typeset(
    text_,
    font_size_,
    Size::make(static_cast<float>(content_width()), std::numeric_limits<float>::max())
  );
  set_content_size(content_width(), static_cast<std::uint32_t>(std::max(kMinHeight, size.height)));
}

void LyricsWindow::change_font_size(const float delta) {
  const auto next = std::clamp(font_size_ + delta, kMinFontSize, kMaxFontSize);
  if (next == font_size_) return;
  font_size_ = next;
  update_layout();
}
