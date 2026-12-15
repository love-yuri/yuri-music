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

} // namespace controls::player_bar

using controls::player_bar::TransportIcon;

/**
 * 绘制顺序或随机播放图标。
 * @param canvas 原点为图标中心的画布
 * @param shuffle 是否为随机播放
 * @param color 图标颜色
 */
void draw_mode(Canvas *canvas, bool shuffle, Color color);

/**
 * 绘制上一首或下一首图标。
 * @param canvas 原点为图标中心的画布
 * @param previous 是否绘制上一首
 * @param paint 图标画笔
 */
void draw_skip(Canvas *canvas, bool previous, const Paint &paint);

/**
 * 绘制播放、暂停或加载中的图标。加载图标随帧时钟旋转，显示期间要持续请求重绘。
 * @param canvas 原点为图标中心的画布
 * @param icon 要绘制的图标
 */
void draw_playback(Canvas *canvas, TransportIcon icon);

export namespace controls::player_bar {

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

  /**
   * 绘制按钮自身的图标和交互样式。
   * @param canvas 目标画布
   */
  void paint(Canvas *canvas) override;

private:
  static constexpr float kPrimarySize = 48.0f; // 播放按钮边长
  static constexpr float kSideSize = 42.0f;    // 其他按钮边长

  TransportIcon icon_;                // 当前图标
  bool primary_;                      // 是否为播放主按钮
  bool active_ = false;               // 是否使用强调色
  std::optional<Color> icon_color_;   // 自定义前景色，默认沿用播放栏配色
  std::optional<Color> icon_outline_; // 透明窗口上的切歌图标描边
};

TransportButton::TransportButton(const TransportIcon icon, const bool primary, Widget *parent) :
  Button("", parent), icon_(icon), primary_(primary) {
  const float size = primary ? kPrimarySize : kSideSize;
  set_min_width(0.0f);
  set_preferred_width(size);
  set_fixed_height(size);
  set_vertical_alignment(ui::layout::VerticalAlignment::Center);
}

void TransportButton::set_icon(const TransportIcon icon, const bool active) {
  if (icon_ != icon || active_ != active) {
    icon_ = icon;
    active_ = active;
    // 图标不是控件内容，切换后要请求重绘
    request_repaint();
  }
  set_enabled(icon != TransportIcon::Loading);
}

void TransportButton::set_icon_color(const Color color, const std::optional<Color> outline) {
  icon_color_ = color;
  icon_outline_ = outline;
  request_repaint();
}

void TransportButton::paint(Canvas *canvas) {
  const float nominal_width = primary_ ? kPrimarySize : kSideSize;
  const auto button_state = state();
  const bool highlighted =
    button_state == ButtonState::Hovered || button_state == ButtonState::Pressed;
  const float press_scale = button_state == ButtonState::Pressed ? 0.92f : 1.0f;
  const float scale = std::min(1.0f, width() / nominal_width) * press_scale;
  if (scale <= 0.0f) return;

  canvas->save();
  canvas->translate(width() * 0.5f, height() * 0.5f);
  canvas->scale(scale, scale);
  if (primary_) {
    const auto fill = highlighted ? kAccentHot : kAccent;
    canvas->draw_circle(0.0f, 0.0f, 24.0f, PaintDesc { .color = fill });
    canvas->draw_circle(-5.0f, -5.5f, 4.0f, PaintDesc { .color = from_argb(22, 255, 255, 255) });
    if (icon_ == TransportIcon::Loading) {
      if (auto *host = attached_window()) host->request_animation_frame();
    }
    draw_playback(canvas, icon_);
  } else {
    if (highlighted && !icon_outline_) {
      canvas->draw_circle(0.0f, 0.0f, 19.0f, PaintDesc { .color = from_argb(66, 255, 255, 255) });
    }
    const auto color =
      icon_color_.value_or(active_ ? kAccent : (highlighted ? kTextPrimary : kTextSecondary));
    switch (icon_) {
      case TransportIcon::Repeat:
      case TransportIcon::Shuffle: draw_mode(canvas, icon_ == TransportIcon::Shuffle, color); break;
      case TransportIcon::Previous:
      case TransportIcon::Next: {
        const bool previous = icon_ == TransportIcon::Previous;
        if (icon_outline_) {
          canvas->save();
          draw_skip(
            canvas,
            previous,
            PaintDesc { .color = *icon_outline_, .stroke_width = 2.f, .style = PaintStyle::Stroke }
          );
          canvas->restore();
        }
        draw_skip(
          canvas, previous, PaintDesc { .color = icon_outline_ && highlighted ? kAccentHot : color }
        );
        break;
      }
      default:
        draw_speaker(canvas, Point::make(0.0f, 0.0f), icon_ == TransportIcon::Muted, color);
        break;
    }
  }
  canvas->restore();
}

} // namespace controls::player_bar

void draw_mode(Canvas *canvas, const bool shuffle, const Color color) {
  Paint line = PaintDesc { .color = color, .stroke_width = 1.8f, .style = PaintStyle::Stroke };
  line.set_stroke_cap(StrokeCap::Round);
  line.set_stroke_join(StrokeJoin::Round);

  PathBuilder arrows;
  if (shuffle) {
    arrows.move_to(-7.0f, -5.0f).line_to(-3.0f, -5.0f).line_to(3.0f, 5.0f).line_to(7.0f, 5.0f);
    arrows.move_to(-7.0f, 5.0f).line_to(-3.0f, 5.0f).line_to(3.0f, -5.0f).line_to(7.0f, -5.0f);
    arrows.move_to(4.0f, 2.0f).line_to(7.0f, 5.0f).line_to(4.0f, 8.0f);
    arrows.move_to(4.0f, -8.0f).line_to(7.0f, -5.0f).line_to(4.0f, -2.0f);
  } else {
    arrows.move_to(-7.0f, -4.0f).line_to(7.0f, -4.0f);
    arrows.move_to(4.0f, -7.0f).line_to(7.0f, -4.0f).line_to(4.0f, -1.0f);
    arrows.move_to(7.0f, 4.0f).line_to(-7.0f, 4.0f);
    arrows.move_to(-4.0f, 1.0f).line_to(-7.0f, 4.0f).line_to(-4.0f, 7.0f);
  }
  canvas->draw_path(arrows.detach(), line);
}

void draw_skip(Canvas *canvas, const bool previous, const Paint &paint) {
  if (previous) canvas->scale(-1.0f, 1.0f);
  PathBuilder triangle;
  triangle.move_to(-5.5f, -6.5f).line_to(2.5f, 0.0f).line_to(-5.5f, 6.5f).close();
  canvas->draw_path(triangle.detach(), paint);
  canvas->draw_rect(Rect::make_xywh(4.0f, -6.5f, 2.0f, 13.0f), paint);
}

void draw_playback(Canvas *canvas, const TransportIcon icon) {
  Paint paint = PaintDesc { .color = colors::white };
  if (icon == TransportIcon::Loading) {
    constexpr int kDots = 8;
    const float time = static_cast<float>(profiling::frame_clock.now % 1000000ULL) / 1000000.0f;
    for (int i = 0; i < kDots; ++i) {
      const float phase = static_cast<float>(i) / kDots;
      const float angle = (phase + time) * 2.0f * std::numbers::pi_v<float>;
      paint.set_alpha_f(0.3f + phase * 0.7f);
      canvas->draw_circle(std::cos(angle) * 6.2f, std::sin(angle) * 6.2f, 1.55f, paint);
    }
  } else if (icon == TransportIcon::Pause) {
    canvas->draw_round_rect(Rect::make_xywh(-5.4f, -6.2f, 3.2f, 12.4f), 1.3f, 1.3f, paint);
    canvas->draw_round_rect(Rect::make_xywh(2.2f, -6.2f, 3.2f, 12.4f), 1.3f, 1.3f, paint);
  } else {
    constexpr float kBaseX = -16.0f / 3.0f;
    PathBuilder triangle;
    triangle.move_to(kBaseX + 16.0f, 0.0f).line_to(kBaseX, -10.0f).line_to(kBaseX, 10.0f).close();
    canvas->draw_path(triangle.detach(), paint);
  }
}
