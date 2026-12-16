export module lyrics_window;

import std;
import components;
import models;
import player;
import qq_music_api;
import yuri.core;
import yuri.graphics;
import yuri.platform;
import yuri.ui;
import :text;
#ifdef _WIN32
import win32;
#endif

using namespace yuri;
using namespace graphics;
using namespace ui;
using namespace ui::layout;
using namespace ui::render;
using controls::player_bar::TransportButton;
using controls::player_bar::TransportIcon;
using qqmusic_api::song::LrcLine;

constexpr std::string_view kWindowTitle = "桌面歌词";  // 窗口标题和空闲时的占位文字
constexpr float kInset = 8.f;                          // 按钮和边框的间距
constexpr float kButtonSize = 42.f;                    // 切歌按钮点击区域
constexpr float kSideSpace = kButtonSize + 2 * kInset; // 两侧各自预留的操作空间
constexpr float kMinWidth = 168.f;                     // 保证右键菜单完整显示
constexpr float kMinHeight = 172.f;                    // 四项右键菜单及上下留白
constexpr float kDefaultFontSize = 26.f;               // 默认字号
constexpr float kMinFontSize = 24.f;                   // 最小字号
constexpr float kMaxFontSize = 72.f;                   // 最大字号
constexpr float kFontSizeStep = 2.f;                   // 字号调整步长
constexpr float kFitFloor = 14.f;                      // 极窄区域折行后仍过高时的最小显示字号
constexpr float kDragThreshold = 4.f;                  // 区分点击和拖动的位移阈值
constexpr float kRadius = 18.f;                        // 悬停面板圆角
constexpr Color kHoverBorder = 0x60283346;             // 悬停面板边线
constexpr std::uint64_t kSyncIntervalMs = 16;          // 播放时的进度采样间隔
constexpr std::uint64_t kPausedIntervalMs = 100;       // 暂停时仅检查是否发生跳转
constexpr std::uint32_t kCanvasWidth = 1120;           // 合成器管理位置时为左右展开预留的宽度
constexpr WindowHints kWindowHints {
  .decorated = false,
  .resizable = false,
  .floating = true,
  .transparent = true,
  .focus_on_show = false,
  .tool_window = true,
}; // 桌面歌词窗口的原生样式

/** 歌词悬停面板，首次进入需要命中字形，展开后允许穿过留白操作按钮。 */
class LyricsPanel final : public MouseWidget {
public:
  /**
   * 挂载歌词和两侧的播放控制。
   * @param parent 窗口内容容器
   */
  explicit LyricsPanel(Widget *parent);

  /**
   * 排版当前歌词并更新面板尺寸。
   * @param text 整句歌词
   * @param size 歌词字号
   * @param available 以当前中心为基准的可用区域
   */
  Size typeset(std::string_view text, float size, Size available);

  /**
   * 同步当前歌词的已唱比例。
   * @param progress 已唱比例
   */
  void set_progress(const float progress) const {
    text_->set_progress(progress);
  }

  /**
   * 收集应当响应指针的区域，坐标相对窗口内容区：收起时只有字形及其描边，展开后是整块面板。
   * @param rects 接收区域
   */
  void collect_hit_areas(std::vector<platform::InputRect> &rects) const;

  /**
   * 悬停时仅绘制细边框。
   * @param canvas 目标画布
   */
  void paint(Canvas *canvas) override;

  Signal<Point> drag_requested;      // 相对按下位置的逻辑像素偏移
  Signal<> drag_finished;            // 拖动结束后按新位置排版
  Signal<> doubleClicked;            // DSL 双击操作
  Signal<float> font_size_requested; // 滚轮调整字号

protected:
  /**
   * 指针进入时检查是否落在笔画上。
   * @param x 横坐标
   * @param y 纵坐标
   */
  void on_mouse_enter(float x, float y) override;

  /**
   * 离开面板后隐藏操作。
   * @param x 横坐标
   * @param y 纵坐标
   */
  void on_mouse_leave(float x, float y) override;

  /**
   * 检查笔画命中或开始拖动。
   * @param x 横坐标
   * @param y 纵坐标
   */
  bool on_mouse_move(float x, float y) override;

  /**
   * 记录拖动起点。
   * @param button 鼠标按键
   * @param x 横坐标
   * @param y 纵坐标
   */
  bool on_mouse_press(MouseButton button, float x, float y) override;

  /**
   * 仅对没有发生拖动的点击识别双击。
   * @param button 鼠标按键
   * @param x 横坐标
   * @param y 纵坐标
   */
  bool on_mouse_release(MouseButton button, float x, float y) override;

  /**
   * 系统取消捕获时清理拖动状态。
   * @param button 被取消的按键
   */
  void on_mouse_cancel(MouseButton button) override;

  /**
   * 调整歌词字号。
   * @param delta_x 水平滚动量
   * @param delta_y 垂直滚动量
   */
  bool on_mouse_wheel(float delta_x, float delta_y) override;

private:
  LyricsText *text_ = nullptr;                          // 居中的歌词正文
  Property<bool> revealed_;                             // 边框和切歌按钮共用的悬停状态
  Point press_;                                         // 按下位置相对面板中心的偏移
  bool dragging_ = false;                               // 已超过拖动阈值，松手时忽略点击
  Point last_click_;                                    // 上次单击的位置
  std::chrono::steady_clock::time_point clicked_at_ {}; // 上次单击时刻
};

/** 透明置顶的桌面歌词窗口。 */
export class LyricsWindow final : public Window {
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
   * @param song 正在播放的歌曲
   */
  void load_lyrics(const SongInfo &song);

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
  bool shown_ = false;                                        // 桌面歌词是否显示
};

/**
 * 生成与播放栏共用的切歌按钮。
 * @param icon 上一首或下一首
 * @param revealed 面板是否展开
 */
dsl::ComponentNode<TransportButton>
skip_button(const TransportIcon icon, const Property<bool> &revealed) {
  const bool previous = icon == TransportIcon::Previous;
  return dsl::Component<TransportButton>(icon, false)
    .fixed_size(kButtonSize, kButtonSize)
    .visible(revealed)
    .configure([](TransportButton &button) {
      button.set_icon_color(colors::white, 0xff101520);
      button.set_cursor(CursorShape::Hand);
    })
    .on<&TransportButton::clicked>([previous] {
      auto &playlist = player::playlist_player();
      if (previous) {
        playlist.previous();
      } else {
        playlist.next();
      }
    });
}

/**
 * 把内容区的矩形换算成原生窗口的输入区域。
 * @param rect 内容区逻辑像素矩形
 * @return 输入区域
 */
platform::InputRect to_input_rect(const Rect &rect) noexcept {
  return { rect.x(), rect.y(), rect.width(), rect.height() };
}

LyricsPanel::LyricsPanel(Widget *parent) : MouseWidget(parent) {
  dsl::HBox()
    .padding(Insets(kInset, 0.f))
    .spacing(kInset)(
      skip_button(TransportIcon::Previous, revealed_),
      dsl::Component<LyricsText>().ref(text_).flex(1.f),
      skip_button(TransportIcon::Next, revealed_)
    )
    .mount(this);
}

Size LyricsPanel::typeset(const std::string_view text, const float size, const Size available) {
  constexpr float kVerticalPadding = 20.f; // 正文上下留白总和
  const float max_width = available.width - 2 * kSideSpace;
  const float max_height = available.height - kVerticalPadding;
  auto display_size = std::min(size, max_width);
  auto body = text_->typeset(text, display_size, max_width);
  // 窗口拖到屏幕边缘后可用高度可能很小。只缩放这一句，不改变用户选择的字号。
  while (body.height > max_height && display_size > kFitFloor) {
    display_size =
      std::max(kFitFloor, std::floor(display_size * std::sqrt(max_height / body.height)));
    body = text_->typeset(text, display_size, max_width);
  }
  const auto width = std::max(kMinWidth, std::ceil(body.width + 2 * kSideSpace));
  const auto height = std::max(kButtonSize + 2 * kInset, std::ceil(body.height + kVerticalPadding));
  set_fixed_size(width, height);
  return Size::make(width, height);
}

void LyricsPanel::paint(Canvas *canvas) {
  if (!revealed_.get()) return;
  const auto panel = local_bounds().make_inset(0.5f, 0.5f);
  canvas->draw_round_rect(
    panel,
    kRadius,
    kRadius,
    PaintDesc { .color = kHoverBorder, .stroke_width = 1.f, .style = PaintStyle::Stroke }
  );
}

void LyricsPanel::on_mouse_enter(const float x, const float y) {
  if (!revealed_.get() && text_->hits_ink(x - text_->x(), y - text_->y())) {
    revealed_.set(true);
    set_cursor(CursorShape::Move);
  }
}

void LyricsPanel::on_mouse_leave(const float, const float) {
  if (is_pressed()) return;
  clicked_at_ = {};
  revealed_.set(false);
  set_cursor(std::nullopt);
}

bool LyricsPanel::on_mouse_move(const float x, const float y) {
  if (!is_pressed()) {
    on_mouse_enter(x, y);
    return false;
  }
  // 换行会改变面板宽度，使用中心相对坐标，避免按住时窗口跟着句长跳动。
  const auto delta = Point::make(x - width() * 0.5f - press_.x, y - height() * 0.5f - press_.y);
  if (!dragging_ && std::hypot(delta.x, delta.y) < kDragThreshold) return false;
  dragging_ = true;
  clicked_at_ = {};
  drag_requested.emit(delta);
  return true;
}

bool LyricsPanel::on_mouse_press(const MouseButton button, const float x, const float y) {
  if (button != MouseButton::Left) return false;
  press_ = Point::make(x - width() * 0.5f, y - height() * 0.5f);
  return true;
}

bool LyricsPanel::on_mouse_release(const MouseButton button, const float x, const float y) {
  if (button != MouseButton::Left) return false;
  if (!is_hovered()) on_mouse_leave(x, y);
  if (std::exchange(dragging_, false)) {
    drag_finished.emit();
    return true;
  }
  if (!is_hovered()) return false;
#ifdef _WIN32
  const auto interval = std::chrono::milliseconds(win32::GetDoubleClickTime());
#else
  constexpr auto interval = std::chrono::milliseconds(400);
#endif
  const auto now = std::chrono::steady_clock::now();
  if (
    now - clicked_at_ <= interval
    && std::hypot(x - last_click_.x, y - last_click_.y) < kDragThreshold
  ) {
    clicked_at_ = {};
    doubleClicked.emit();
  } else {
    clicked_at_ = now;
    last_click_ = Point::make(x, y);
  }
  return true;
}

void LyricsPanel::on_mouse_cancel(const MouseButton button) {
  if (button != MouseButton::Left) return;
  dragging_ = false;
  on_mouse_leave(0.f, 0.f);
}

bool LyricsPanel::on_mouse_wheel(const float, const float delta_y) {
  if (delta_y == 0.f) return false;
  font_size_requested.emit(std::copysign(kFontSizeStep, delta_y));
  return true;
}

void LyricsPanel::collect_hit_areas(std::vector<platform::InputRect> &rects) const {
  if (revealed_.get()) {
    // 面板直接挂在内容根上，自身坐标就是内容区坐标
    rects.push_back(to_input_rect(local_bounds().make_offset(x(), y())));
    return;
  }
  // 描边画在字形位图之外，按描边的一半向外扩，看得见的笔画都能点到
  const auto outset = text_->outline_width() * 0.5f + 1.f;
  std::vector<Rect> glyphs;
  text_->collect_ink_bounds(glyphs);
  for (const auto &glyph : glyphs) {
    rects.push_back(to_input_rect(
      glyph.make_outset(outset, outset).make_offset(x() + text_->x(), y() + text_->y())
    ));
  }
}

LyricsWindow::LyricsWindow() :
  Window(kCanvasWidth, static_cast<std::uint32_t>(kMinHeight), kWindowTitle, kWindowHints) {
  auto &audio = player::bass24_player();
  dsl::VBox(Alignment::Center)(
    dsl::Component<LyricsPanel>()
      .ref(panel_)
      .align(Alignment::Center)
      .on_double_click<&player::AudioPlayer::toggle>(&audio)
      .on<&LyricsPanel::drag_requested, &LyricsWindow::move_by>(this)
      .on<&LyricsPanel::drag_finished, &LyricsWindow::update_layout>(this)
      .on<&LyricsPanel::font_size_requested, &LyricsWindow::change_font_size>(this)
      .context_menu(
        dsl::Menu(
          dsl::MenuItem("字号增大").on_click([this] {
            change_font_size(kFontSizeStep);
          }),
          dsl::MenuItem("字号减小").on_click([this] {
            change_font_size(-kFontSizeStep);
          }),
          dsl::MenuItem("关闭桌面歌词").on_click([this] {
            close();
          })
        )
      )
  ).mount(&content());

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
  load_lyrics(*song);
  sync_position();
}

void LyricsWindow::on_state_changed(const player::PlaybackState) {
  sync_position();
  stop_ticker();
  sync_ticker();
}

void LyricsWindow::load_lyrics(const SongInfo &song) {
  lines_.clear();
  const auto request = ++request_id_;
  thread_manager->addTask([this, lifetime = std::weak_ptr(lifetime_), mid = song.mid, request] {
    std::vector<LrcLine> lines;
    try {
      lines = qqmusic_api::song::parse_lrc(qqmusic_api::song::get_song_lyrics(mid));
    } catch (const std::exception &error) {
      warn("加载桌面歌词失败: {}", error.what());
    }
    dispatcher.post([this, lifetime, request, lines = std::move(lines)]() mutable {
      // 窗口已销毁或切歌后迟到的歌词直接丢弃
      if (lifetime.expired() || request != request_id_) {
        return;
      }
      lines_ = std::move(lines);
      sync_position();
    });
  });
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
