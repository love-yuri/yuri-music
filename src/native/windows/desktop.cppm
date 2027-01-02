export module music.desktop;

import std;
import components;
import music.library;
import yuri.core;
import yuri.ui;
import yuri.graphics;
import yuri.platform;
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

constexpr float kInset = 8.f;                          // 按钮和边框的间距
constexpr float kButtonSize = 42.f;                    // 切歌按钮点击区域
constexpr float kSideSpace = kButtonSize + 2 * kInset; // 两侧各自预留的操作空间
constexpr float kFitFloor = 14.f;                      // 极窄区域折行后仍过高时的最小显示字号
constexpr float kDragThreshold = 4.f;                  // 区分点击和拖动的位移阈值
constexpr float kRadius = 18.f;                        // 悬停面板圆角
constexpr Color kHoverBorder = 0x60283346;             // 悬停面板边线
export constexpr float kMinWidth = 168.f;              // 保证右键菜单完整显示
export constexpr float kMinHeight = 172.f;             // 四项右键菜单及上下留白
export constexpr float kFontSizeStep = 2.f;            // 字号调整步长

/** 歌词悬停面板，首次进入需要命中字形，展开后允许穿过留白操作按钮。 */
export class LyricsPanel final : public MouseWidget {
public:
  /**
   * 挂载歌词和两侧的播放控制。
   * @param parent 窗口内容容器
   */
  LyricsPanel(Widget *parent, dsl::Create content);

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
  Signal<> toggle_requested;         // 双击切换播放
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
  Property<bool> &revealed_;                            // 边框和切歌按钮共用的悬停状态
  Point press_;                                         // 按下位置相对面板中心的偏移
  bool dragging_ = false;                               // 已超过拖动阈值，松手时忽略点击
  Point last_click_;                                    // 上次单击的位置
  std::chrono::steady_clock::time_point clicked_at_ {}; // 上次单击时刻
};

/**
 * 把内容区的矩形换算成原生窗口的输入区域。
 * @param rect 内容区逻辑像素矩形
 * @return 输入区域
 */
export platform::InputRect to_input_rect(const Rect &rect) noexcept {
  return { rect.x(), rect.y(), rect.width(), rect.height() };
}

/** 只在挂载时定位一次原生字形控件，之后进度更新直接命中它。 */
LyricsText *find_text(Widget &node) {
  if (auto *ink = dynamic_cast<LyricsText *>(&node)) return ink;
  for (auto *child : node.children())
    if (auto *ink = find_text(*child)) return ink;
  return nullptr;
}

LyricsPanel::LyricsPanel(Widget *parent, dsl::Create content) :
  MouseWidget(parent), revealed_(music::library().lyric_tools) {
  revealed_ = false;
  set_layout(new LayersLayout());
  set_horizontal_alignment(HorizontalAlignment::Center);
  set_vertical_alignment(VerticalAlignment::Center);
  dsl::mount_into(*this, std::move(content));
  text_ = find_text(*this);
  if (!text_) throw std::logic_error("LyricsSurface 需要一个常驻的 LyricInk");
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
  const auto local = text_->map_from_ancestor(this, { x, y });
  if (!revealed_.get() && text_->hits_ink(local.x, local.y)) {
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
    toggle_requested.emit();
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
  const auto offset = text_->map_from_ancestor(this, {});
  for (const auto &glyph : glyphs) {
    rects.push_back(
      to_input_rect(glyph.make_outset(outset, outset).make_offset(x() - offset.x, y() - offset.y))
    );
  }
}

namespace music {

ui::dsl::Create arrow(TransportIcon icon, std::function<void()> action) {
  return dsl::Component<TransportButton>(icon, false)
    .configure([](TransportButton &key) {
      key.set_icon_color(colors::white, 0xff101520);
    })
    .on<&TransportButton::clicked>(std::move(action))
    .take();
}

} // namespace music

export namespace music {

ui::dsl::Create LyricsSurface(std::function<void()> onToggle, ui::dsl::Create content) {
  return [onToggle = std::move(onToggle), content = std::move(content)](Widget &parent) mutable {
    auto *panel = new LyricsPanel(&parent, std::move(content));
    if (onToggle) panel->connect(panel->toggle_requested, onToggle);
    return panel;
  };
}

ui::dsl::Create LyricInk() {
  return dsl::Component<LyricsText>().flex(1.f).take();
}

ui::dsl::Create DesktopPrevious(std::function<void()> onClick) {
  return arrow(TransportIcon::Previous, std::move(onClick));
}

ui::dsl::Create DesktopNext(std::function<void()> onClick) {
  return arrow(TransportIcon::Next, std::move(onClick));
}

const ui::Property<bool> &revealed() {
  return library().lyric_tools;
}

void increase_font() {
  library().lyric_size_requested.emit(kFontSizeStep);
}

void decrease_font() {
  library().lyric_size_requested.emit(-kFontSizeStep);
}

void close_lyrics() {
  library().close_lyrics.emit();
}

} // namespace music
