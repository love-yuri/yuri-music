export module components:player_bar_transport_button;

import std;
import yuri.core;
import yuri.graphics;
import yuri.ui;
import :player_bar_style;

using namespace yuri;

using namespace graphics;
using ui::Widget;
using namespace ui::components;
using ui::render::PaintDesc;

export namespace controls::player_bar {

/** 播放器按钮的图标，坐标以按钮中心为原点。 */
enum class TransportIcon {
  Repeat,   // 顺序播放
  Shuffle,  // 随机播放
  Previous, // 上一首
  Next,     // 下一首
  Play,     // 播放
  Pause,    // 暂停
  Loading,  // 加载中
  Volume,   // 普通音量
  Muted,    // 静音
};

/** 复用 Button 事件和捕获逻辑的播放栏图标按钮。 */
class TransportButton : public Button {
public:
  /**
   * 创建播放控制按钮。
   * @param icon 初始图标
   * @param primary 是否为强调显示的播放键
   * @param parent 父控件
   */
  TransportButton(TransportIcon icon, bool primary, Widget *parent);

  /**
   * 同步当前图标和选中样式。
   * @param icon 要显示的图标
   * @param active 是否使用强调色
   */
  void set_icon(TransportIcon icon, bool active = false);

  /**
   * 指定次要按钮图标的前景色，透明窗口可为切歌图标添加描边。
   * @param color 图标颜色
   * @param outline 切歌图标的描边色
   */
  void set_icon_color(Color color, std::optional<Color> outline = std::nullopt);

  /** 缩小次要按钮的悬停底色，保留整个点击区域。 */
  void layout_children() override;

  /**
   * 处理加载旋转和透明歌词窗口的图标描边。
   * @param canvas 目标画布
   */
  void paint(Canvas *canvas) override;

private:
  /** 更新主题色和按钮状态。 */
  void update_style();

  TransportIcon symbol_;              // 当前图标
  bool primary_;                      // 是否为播放主按钮
  bool active_ = false;               // 是否使用强调色
  std::optional<Color> icon_color_;   // 自定义前景色，默认沿用播放栏配色
  std::optional<Color> icon_outline_; // 透明窗口上的切歌图标描边
};

} // namespace controls::player_bar

using namespace controls::player_bar;

/**
 * 创建图标的圆头描边画笔。
 * @param color 描边颜色
 * @param width 线宽
 */
Paint icon_stroke(const Color color, const float width) {
  Paint line = PaintDesc {
    .color = color,
    .stroke_width = width,
    .style = PaintStyle::Stroke,
  };
  line.set_stroke_cap(StrokeCap::Round);
  line.set_stroke_join(StrokeJoin::Round);
  return line;
}

/**
 * 绘制顺序播放或随机播放箭头。
 * @param canvas 以按钮中心为原点的画布
 * @param shuffle 是否随机播放
 * @param color 图标颜色
 */
void draw_mode(Canvas *canvas, const bool shuffle, const Color color) {
  PathBuilder arrows;
  if (shuffle) {
    arrows.move_to(-8, -5).line_to(-6, -5).cubic_to(-1, -5, 0, 5, 5, 5).line_to(8, 5);
    arrows.move_to(-8, 5).line_to(-6, 5).cubic_to(-4.4f, 5, -3.3f, 4, -2.3f, 2.5f);
    arrows.move_to(1.5f, -2.5f).cubic_to(2.5f, -4, 3.6f, -5, 5, -5).line_to(8, -5);
    for (const float y : { -5.f, 5.f }) {
      arrows.move_to(5, y - 3).line_to(8, y).line_to(5, y + 3);
    }
  } else {
    for (const float side : { -1.f, 1.f }) {
      arrows.move_to(-8 * side, -4 * side).line_to(7 * side, -4 * side);
      arrows.move_to(3.5f * side, -7.5f * side)
        .line_to(7 * side, -4 * side)
        .line_to(3.5f * side, -.5f * side);
    }
  }
  canvas->draw_path(arrows.detach(), icon_stroke(color, shuffle ? 2.f : 1.8f));
}

/**
 * 绘制切歌图标，上一首由调用处水平翻转。
 * @param canvas 以按钮中心为原点的画布
 * @param paint 填充或描边画笔
 */
void draw_skip(Canvas *canvas, const Paint &paint) {
  static const auto triangle =
    PathBuilder()
      .move_to(-8, -6)
      .quad_to(-8, -9, -5.6f, -7.3f)
      .line_to(3.4f, -1.2f)
      .quad_to(5.1f, 0, 3.4f, 1.2f)
      .line_to(-5.6f, 7.3f)
      .quad_to(-8, 9, -8, 6)
      .close()
      .detach();
  canvas->draw_path(triangle, paint);
  canvas->draw_round_rect(Rect::make_xywh(5, -8, 3, 16), 1.3f, 1.3f, paint);
}

/**
 * 绘制扬声器及声波或静音标记。
 * @param canvas 以按钮中心为原点的画布
 * @param muted 是否静音
 * @param color 图标颜色
 */
void draw_speaker(Canvas *canvas, const bool muted, const Color color) {
  static const auto horn =
    PathBuilder()
      .move_to(-8, -3)
      .line_to(-5, -3)
      .line_to(-.5f, -7)
      .line_to(-.5f, 7)
      .line_to(-5, 3)
      .line_to(-8, 3)
      .close()
      .detach();
  canvas->draw_path(horn, PaintDesc { .color = color });
  PathBuilder mark;
  if (muted) {
    mark.move_to(3, -3).line_to(8, 3).move_to(8, -3).line_to(3, 3);
  } else {
    mark.move_to(2.5f, -3.5f).quad_to(5.5f, 0, 2.5f, 3.5f);
    mark.move_to(5.5f, -6).quad_to(11, 0, 5.5f, 6);
  }
  canvas->draw_path(mark.detach(), icon_stroke(color, 1.6f));
}

/**
 * 绘制播放主按钮图标。
 * @param canvas 以圆心为原点的画布
 * @param icon 播放、暂停或加载状态
 * @param color 图标颜色
 */
void draw_playback(Canvas *canvas, const TransportIcon icon, const Color color) {
  const Paint fill = PaintDesc { .color = color };
  if (icon == TransportIcon::Pause) {
    // 两杠距圆心等远，保留半像素圆心。
    for (const float x : { -6.f, 1.5f }) {
      canvas->draw_round_rect(Rect::make_xywh(x, -8, 4.5f, 16), 1.6f, 1.6f, fill);
    }
  } else if (icon == TransportIcon::Play) {
    // 仅三角形按填充面积的重心做视觉补偿。
    static const auto triangle =
      PathBuilder()
        .move_to(-5, -6.5f)
        .quad_to(-5, -9.5f, -2.5f, -8)
        .line_to(8, -1.5f)
        .quad_to(10.5f, 0, 8, 1.5f)
        .line_to(-2.5f, 8)
        .quad_to(-5, 9.5f, -5, 6.5f)
        .close()
        .detach();
    canvas->translate(-.15f, 0);
    canvas->draw_path(triangle, fill);
  } else {
    // 三段四分之一圆弧组成加载环。
    constexpr float kControl = 8.f * .55228475f; // 四分之一圆的贝塞尔控制点偏移
    static const auto arc =
      PathBuilder()
        .move_to(0, -8)
        .cubic_to(kControl, -8, 8, -kControl, 8, 0)
        .cubic_to(8, kControl, kControl, 8, 0, 8)
        .cubic_to(-kControl, 8, -8, kControl, -8, 0)
        .detach();
    canvas->rotate(static_cast<float>(profiling::frame_clock.now % 1000000ULL) * 0.00036f);
    canvas->draw_path(arc, icon_stroke(color, 1.8f));
  }
}

TransportButton::TransportButton(const TransportIcon icon, const bool primary, Widget *parent) :
  Button("", parent), symbol_(icon), primary_(primary) {
  set_cursor(ui::CursorShape::Hand);
  set_min_width(0.f);
  set_preferred_width(primary ? 42.f : 38.f);
  set_fixed_height(primary ? 42.f : 36.f);
  set_vertical_alignment(ui::layout::VerticalAlignment::Center);
  Button::set_enabled(icon != TransportIcon::Loading);
  update_style();
}

void TransportButton::set_icon(const TransportIcon icon, const bool active) {
  if (symbol_ == icon && active_ == active) return;
  symbol_ = icon;
  active_ = active;
  set_enabled(icon != TransportIcon::Loading);
  update_style();
}

void TransportButton::set_icon_color(const Color color, const std::optional<Color> outline) {
  icon_color_ = color;
  icon_outline_ = outline;
  update_style();
}

void TransportButton::update_style() {
  set_style_override([this](ButtonStyles &styles, const ui::theme::Theme &theme) {
    const auto &palette = theme.colors;
    const bool skip = symbol_ == TransportIcon::Previous || symbol_ == TransportIcon::Next;
    const auto foreground = icon_color_.value_or(skip ? palette.text_title : palette.text_body);
    styles = player_button_styles(palette, primary_, active_ ? palette.accent : foreground);
    if (skip) {
      styles.hovered.background = styles.pressed.background = colors::transparent;
      styles.hovered.foreground = palette.accent;
      styles.pressed.foreground = palette.accent_pressed;
    }
  });
}

void TransportButton::layout_children() {
  Button::layout_children();
  if (!primary_) render_bg_.update(action_background(local_bounds()));
}

void TransportButton::paint(Canvas *canvas) {
  Button::paint(canvas);
  const auto color = style().for_state(state()).foreground;
  canvas->save();
  canvas->clip_rect(local_bounds());
  canvas->translate(width() * .5f, height() * .5f);
  switch (symbol_) {
    case TransportIcon::Repeat:
    case TransportIcon::Shuffle: draw_mode(canvas, symbol_ == TransportIcon::Shuffle, color); break;
    case TransportIcon::Previous:
    case TransportIcon::Next:
      if (symbol_ == TransportIcon::Previous) canvas->scale(-1.f, 1.f);
      if (icon_outline_) draw_skip(canvas, icon_stroke(*icon_outline_, 2.f));
      draw_skip(canvas, PaintDesc { .color = color });
      break;
    case TransportIcon::Volume:
    case TransportIcon::Muted: draw_speaker(canvas, symbol_ == TransportIcon::Muted, color); break;
    case TransportIcon::Loading:
      if (auto *host = attached_window()) host->request_animation_frame();
      [[fallthrough]];
    case TransportIcon::Play:
    case TransportIcon::Pause: draw_playback(canvas, symbol_, color); break;
  }
  canvas->restore();
}
