export module pages:song_detail;

import std;
import player;
import yuri.core;
import yuri.graphics;
import yuri.ui;
import :album_palette;

using namespace yuri;
using namespace graphics;
using namespace ui;
using namespace ui::animation;
using ui::layout::Alignment;
using ui::render::PaintDesc;

namespace pages {

/** 同一画布合成流动背景、封套和光轨。布局、文字、歌词和按键均由 detail.vue 管理。 */
export class AlbumScene final : public Widget {
public:
  AlbumScene(Widget *parent, AlbumPalette &spectrum);

  void activate(bool visible);

  void position(const Rect &sleeve, bool compact) {
    sleeve_ = sleeve;
    compact_ = compact;
    request_repaint();
  }

  void set_cover(const ImagePtr &image);
  void paint(Canvas *canvas) override;

private:
  void draw_background(Canvas *canvas);
  AlbumPalette &spectrum_; // 与频谱共享渲染帧的色标，不经由属性分发
  bool active_ = false;
  ImagePtr cover_;               // 与播放栏共用的封面
  AlbumPalette palette_;         // 当前专辑配色
  AlbumPalette previous_;        // 上一张封面配色
  ImagePtr backdrop_;            // 缓存的渐变背景
  ImagePtr previous_backdrop_;   // 淡出中的背景
  ImagePtr previous_cover_;      // 淡出中的专辑封面
  bool compact_ = false;         // 窄窗口模式
  Rect sleeve_;                  // 专辑封面区域
  float scale_ = 1.f;            // 播放时放大封面
  float cover_alpha_ = 1.f;      // 加载后的封面淡入进度
  float phase_ = 0.f;            // 背景流动相位
  std::uint64_t last_frame_ = 0; // 上次绘制时刻（微秒）
};

/**
 * 从专辑色板生成低分辨率渐变，平滑的弧线将暖、冷色分开，底部压暗以衬托频谱。
 * @param palette 封面主色和辅助色
 */
ImagePtr make_backdrop(const AlbumPalette &palette) {
  constexpr int kWidth = 160;  // 色场宽度
  constexpr int kHeight = 120; // 色场高度
  std::vector<Channel> pixels(kWidth * kHeight * 4);
  for (int j = 0; j < kHeight; ++j) {
    for (int i = 0; i < kWidth; ++i) {
      const auto x = static_cast<float>(i) / kWidth;
      const auto y = static_cast<float>(j) / kHeight;
      const auto field = [&](const float u, const float v, const float sx, const float sy) {
        const auto dx = (x - u) / sx;
        const auto dy = (y - v) / sy;
        return std::exp(-dx * dx - dy * dy);
      };
      const auto bend = std::sin(5.f * x + .35f) * .16f;
      const auto left = field(.22f, .35f, .30f, .48f);
      const auto right = field(.87f, .34f + bend, .32f, .38f);
      const auto rim = field(.45f, .54f + bend, .58f, .19f);
      auto color = lerp_premul(palette.base, palette.lights[0], left * .94f);
      color = lerp_premul(color, palette.lights[2], rim * .66f);
      color = lerp_premul(color, palette.lights[1], right * .83f);
      const auto index = (j * kWidth + i) * 4;
      pixels[index] = color_red(color);
      pixels[index + 1] = color_green(color);
      pixels[index + 2] = color_blue(color);
      pixels[index + 3] = 255;
    }
  }
  return Image::from_rgba(kWidth, kHeight, pixels);
}

/**
 * 封面后方两条交错的细轨道，光点随播放缓慢掠过边缘。
 * @param canvas 目标画布
 * @param sleeve 封面位置
 * @param palette 轨道颜色
 * @param phase 播放相位
 */
void draw_orbits(
  Canvas *canvas,
  const Rect &sleeve,
  const AlbumPalette &palette,
  const float phase
) {
  const auto w = sleeve.width();
  for (int i = 0; i < 2; ++i) {
    canvas->save();
    canvas->translate(sleeve.center_x(), sleeve.center_y());
    canvas->rotate((i ? 49.f : -32.f) + 7.f * std::sin(phase + i));
    const auto rx = w * (i ? .68f : .73f);
    const auto ry = w * (i ? .55f : .49f);
    const auto ink = palette.spectrum[i ? 1 : 3];
    canvas->draw_oval(
      Rect::make_xywh(-rx, -ry, 2.f * rx, 2.f * ry),
      PaintDesc {
        .color = with_alpha(ink, i ? 42 : 85), .stroke_width = 1.f, .style = PaintStyle::Stroke }
    );
    const auto t = i ? 2.1f - phase * 1.12f : phase * 1.46f + .38f;
    const auto x = rx * std::cos(t);
    const auto y = ry * std::sin(t);
    for (int r = 3; r > 0; --r) {
      canvas->draw_circle(x, y, 4.f * r, PaintDesc { .color = with_alpha(ink, 26) });
    }
    canvas->draw_circle(x, y, i ? 2.7f : 3.6f, PaintDesc { .color = ink });
    canvas->restore();
  }
}

/**
 * 缺少专辑图时，绘制带有日落和水面倒影的封套。
 * @param canvas 已裁剪到封套的画布
 * @param bounds 封套边界
 */
void draw_default_sleeve(Canvas *canvas, const Rect &bounds) {
  constexpr Color kSun = 0xffffc49e; // 暮色中的太阳
  const auto w = bounds.width();
  canvas->draw_rect(bounds, PaintDesc { .color = 0xff945676 });
  canvas->draw_circle(bounds.center_x(), bounds.center_y(), w * .24f, PaintDesc { .color = kSun });
  const auto sea = Rect::make_xywh(bounds.left, bounds.center_y(), w, w * .5f);
  canvas->draw_rect(sea, PaintDesc { .color = 0xff262844 });
  for (int i = 0; i < 24; ++i) {
    const auto t = i / 24.f;
    const auto half = w * (.24f - .21f * t) * (.82f + .18f * std::sin(i * 2.5f));
    const auto x = bounds.center_x() + .035f * w * std::sin(i * 1.7f);
    const auto y = sea.top + w * (.01f + t * .45f);
    canvas->draw_line(
      x - half,
      y,
      x + half,
      y,
      PaintDesc { .color = with_alpha_f(kSun, 1.f - t), .stroke_width = w * .011f }
    );
  }
}

AlbumScene::AlbumScene(Widget *parent, AlbumPalette &spectrum) :
  Widget(parent), spectrum_(spectrum) {
  set_hit_test_mode(HitTestMode::Ignore);
  connect(player::bass24_player().state_changed, [this](const player::PlaybackState state) {
    if (!active_) return;
    const float target = state == player::PlaybackState::playing ? 1.f : .92f;
    if (style::prefers_reduced_motion())
      scale_ = target;
    else
      start_animation(scale_, target, 430.f, &scale_, CubicBezier::EaseOut());
    request_repaint();
  });
}

void AlbumScene::activate(bool visible) {
  active_ = visible;
  if (!visible) {
    animation_manager->cancel(&scale_);
    animation_manager->cancel(&cover_alpha_);
    cover_alpha_ = 1.f;
    previous_cover_.reset();
    previous_backdrop_.reset();
    return;
  }
  const float target =
    player::bass24_player().state() == player::PlaybackState::playing ? 1.f : .92f;
  scale_ = style::prefers_reduced_motion() ? target : .88f;
  if (scale_ != target) start_animation(scale_, target, 550.f, &scale_, CubicBezier::EaseOut());
  request_repaint();
}

void AlbumScene::set_cover(const ImagePtr &image) {
  if (backdrop_ && cover_ == image) return;
  // 快速切歌会先收到空封面再收到新图，仍从当前最清晰的一张淡出。
  if (!active_ || !previous_backdrop_ || cover_alpha_ >= .5f) {
    previous_ = palette_;
    previous_cover_ = cover_;
    previous_backdrop_ = backdrop_;
  }
  cover_ = image;
  palette_ = AlbumPalette::extract(image);
  backdrop_ = make_backdrop(palette_);
  animation_manager->cancel(&cover_alpha_);
  cover_alpha_ = 1.f;
  if (active_ && previous_backdrop_ && !style::prefers_reduced_motion()) {
    cover_alpha_ = 0.f;
    start_animation(0.f, 1.f, 620.f, &cover_alpha_, CubicBezier::EaseInOut());
  } else {
    previous_backdrop_.reset();
    previous_cover_.reset();
  }
  request_repaint();
}

void AlbumScene::draw_background(Canvas *canvas) {
  const auto now = profiling::frame_clock.now;
  if (active_ && player::bass24_player().state() == player::PlaybackState::playing) {
    if (!style::prefers_reduced_motion())
      phase_ += std::min(.1f, static_cast<float>(now - last_frame_) * .000001f) * .21f;
    if (auto *host = attached_window()) host->request_animation_frame();
  }
  last_frame_ = now;
  const auto dx = width() * .105f;
  const auto dy = height() * .085f;
  const auto rect = local_bounds().make_outset(dx, dy).make_offset(
    dx * std::sin(phase_), dy * std::sin(phase_ * 1.35f)
  );
  auto colors = palette_;
  if (previous_backdrop_ && cover_alpha_ < 1.f) {
    canvas->draw_image_rect(previous_backdrop_, rect);
    for (std::size_t i = 0; i < colors.spectrum.size(); ++i) {
      colors.spectrum[i] = lerp_premul(previous_.spectrum[i], palette_.spectrum[i], cover_alpha_);
    }
  } else {
    previous_backdrop_.reset();
    previous_cover_.reset();
  }
  if (backdrop_) canvas->draw_image_rect(backdrop_, rect, cover_alpha_);
  spectrum_ = colors;
  if (!compact_ && !sleeve_.is_empty()) draw_orbits(canvas, sleeve_, colors, phase_);
}

void AlbumScene::paint(Canvas *canvas) {
  draw_background(canvas);
  if (sleeve_.is_empty()) return;
  const auto inset = sleeve_.width() * (1.f - scale_) * .5f;
  const auto sleeve = sleeve_.make_outset(-inset, -inset);
  const auto radius = std::min(15.f, sleeve.width() * .06f);
  // 越靠近封面阴影越深，小封面的阴影半径随之缩小。
  const auto spread = std::min(23.f, sleeve.width() * .08f);
  for (int i = 0; i < 16; ++i) {
    const auto t = i / 16.f;
    const auto offset = spread * t;
    const auto shadow = sleeve.make_outset(offset, offset).make_offset(0.f, spread * .42f);
    const auto color = with_alpha_f(0xff060a14, .057f * (1.f - t));
    canvas->draw_round_rect(shadow, radius + offset, radius + offset, PaintDesc { .color = color });
  }
  canvas->save();
  canvas->clip_rrect(RRect::make_rect_xy(sleeve, radius, radius));
  if (cover_) {
    if (cover_alpha_ < 1.f) {
      if (previous_cover_)
        canvas->draw_image_rect(previous_cover_, sleeve);
      else
        draw_default_sleeve(canvas, sleeve);
    }
    canvas->draw_image_rect(cover_, sleeve, cover_alpha_);
  } else {
    draw_default_sleeve(canvas, sleeve);
    if (previous_cover_) canvas->draw_image_rect(previous_cover_, sleeve, 1.f - cover_alpha_);
  }
  canvas->restore();
  canvas->draw_round_rect(
    sleeve,
    radius,
    radius,
    PaintDesc { .color = 0x20ffffff, .stroke_width = 1.f, .style = PaintStyle::Stroke }
  );
}

} // namespace pages
