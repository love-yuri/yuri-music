export module components:player_bar_style;

import yuri.graphics;
import yuri.ui;

using namespace yuri;

using namespace graphics;
using ui::render::PaintDesc;

export namespace controls::player_bar {

inline constexpr Color kAccent = from_argb(255, 218, 52, 92);       // 播放强调色
inline constexpr Color kAccentHot = from_argb(255, 255, 76, 119);   // 悬停强调色
inline constexpr Color kTextPrimary = from_argb(255, 20, 26, 36);   // 标题与歌词颜色
inline constexpr Color kTextSecondary = from_argb(176, 56, 68, 86); // 歌手与按钮颜色
inline constexpr Color kTextMuted = from_argb(122, 54, 65, 82);     // 时长与次要边框颜色

/**
 * 绘制播放器面板、按钮底座和封面共用的圆角阴影。
 * @param canvas 目标画布
 * @param rect 阴影形状的边界
 * @param radius 圆角半径
 * @param sigma 模糊半径
 * @param color 阴影颜色
 */
void draw_shadow(Canvas *canvas, const Rect &rect, float radius, float sigma, Color color);

/**
 * 绘制扬声器图标。
 * @param canvas 目标画布
 * @param center 图标中心
 * @param muted 是否静音
 * @param color 图标颜色
 */
void draw_speaker(Canvas *canvas, Point center, bool muted, Color color);

} // namespace controls::player_bar

void controls::player_bar::draw_shadow(
  Canvas *canvas,
  const Rect &rect,
  const float radius,
  const float sigma,
  const Color color
) {
  Paint blur;
  blur.set_blur_sigma(sigma);
  const auto bounds = rect.make_outset(3.0f * sigma, 3.0f * sigma);
  canvas->save_layer(&bounds, &blur);
  canvas->draw_round_rect(rect, radius, radius, PaintDesc { .color = color });
  canvas->restore();
}

void controls::player_bar::draw_speaker(
  Canvas *canvas,
  const Point center,
  const bool muted,
  const Color color
) {
  canvas->save();
  canvas->translate(center.x, center.y);

  PathBuilder body;
  body.move_to(-7.0f, -4.0f);
  body.line_to(-4.0f, -4.0f);
  body.line_to(0.0f, -7.5f);
  body.line_to(0.0f, 7.5f);
  body.line_to(-4.0f, 4.0f);
  body.line_to(-7.0f, 4.0f);
  body.close();
  canvas->draw_path(body.detach(), PaintDesc { .color = color });

  Paint line = PaintDesc { .color = color, .stroke_width = 1.4f, .style = PaintStyle::Stroke };
  line.set_stroke_cap(StrokeCap::Round);
  if (muted) {
    canvas->draw_line(2.0f, -3.5f, 7.0f, 3.5f, line);
    canvas->draw_line(7.0f, -3.5f, 2.0f, 3.5f, line);
  } else {
    PathBuilder wave;
    wave.move_to(2.0f, -3.5f);
    wave.quad_to(5.0f, 0.0f, 2.0f, 3.5f);
    canvas->draw_path(wave.detach(), line);
  }
  canvas->restore();
}
