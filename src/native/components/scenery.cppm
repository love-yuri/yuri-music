export module music.scenery;

import std;
import yuri.core;
import yuri.ui;
import yuri.graphics;
import music.library;
import pages;

using namespace yuri;
using namespace yuri::graphics;
using ui::render::PaintDesc;
using ui::animation::CubicBezier;

namespace music {

/** 背景和封套绘制共用的低分辨率渐变，纹理只在配色改变时生成。 */
template <typename Sampler>
ImagePtr texture(const int w, const int h, Sampler sample) {
  std::vector<Channel> rgba(w * h * 4);
  for (int j = 0; j < h; ++j) {
    for (int i = 0; i < w; ++i) {
      const auto c = sample(i / float(w), j / float(h));
      const auto index = (j * w + i) * 4;
      rgba[index] = color_red(c);
      rgba[index + 1] = color_green(c);
      rgba[index + 2] = color_blue(c);
      rgba[index + 3] = 255;
    }
  }
  return Image::from_premultiplied_rgba(w, h, std::move(rgba));
}

float glow(const float x, const float y) {
  return std::exp(-x * x - y * y);
}

ImagePtr backdrop(const bool dark, const ImagePtr &image) {
  const auto palette = pages::AlbumPalette::extract(image);
  const auto base = dark ? 0xff161522u : 0xfff8f6f9u;
  const auto rose = dark ? 0xff542d45u : 0xfffadfea;
  const auto violet = dark ? 0xff363259u : 0xffe7e6fc;
  const auto dawn = dark ? 0xff3b273bu : 0xfffaeade;
  return texture(160, 120, [&](const float x, const float y) {
    const auto tint = [&](const Color fallback, int i) {
      return image ? lerp_premul(fallback, palette.lights[i], dark ? .44f : .13f) : fallback;
    };
    auto c = lerp_premul(base, tint(rose, 0), glow((x - .15f) * 2.4f, (y + .23f) * 1.9f));
    c = lerp_premul(c, tint(violet, 1), glow((x - .92f) * 2.85f, (y - .2f) * 1.86f));
    return lerp_premul(c, tint(dawn, 2), glow((x - .68f) * 2.45f, (y - 1.24f) * 3.f));
  });
}

class Background final : public ui::Widget {
public:
  explicit Background(Widget *parent) : Widget(parent) {
    auto &state = library();
    bind(state.artwork, [this](const ImagePtr &image) {
      previous_ = std::move(image_);
      image_ = backdrop(library().dark.get(), image);
      if (!previous_ || ui::style::prefers_reduced_motion()) {
        previous_.reset();
        request_repaint();
        return;
      }
      fade_ = 0.f;
      start_animation(0.f, 1.f, 620.f, &fade_, CubicBezier::EaseInOut());
    });
    connect(ui::theme::theme_changed(), [this](const auto &) {
      image_ = backdrop(library().dark.get(), library().artwork.get());
      previous_.reset();
      request_repaint();
    });
  }

  void paint(Canvas *canvas) override {
    if (fade_ >= 1.f) previous_.reset();
    if (previous_) canvas->draw_image_rect(previous_, local_bounds());
    canvas->draw_image_rect(image_, local_bounds(), previous_ ? fade_ : 1.f);
  }

private:
  ImagePtr image_, previous_;
  float fade_ = 1.f;
};

/** 从日落封套延展到全宽海景，山脊线与水面的多层反射独立生成。 */
ImagePtr dusk_sky() {
  return texture(512, 156, [](const float x, const float y) {
    float band = glow((x - .787f) * 2.9f, (y - .56f) * 2.32f);
    const auto sky = lerp_premul(0xff483459, 0xffd56170, y);
    auto c = lerp_premul(sky, 0xffffac80, std::min(1.f, band * 1.22f));
    c = lerp_premul(c, 0xff632e55, std::clamp((.68f - x) * 1.35f, 0.f, 1.f));
    return c;
  });
}

/** 稳定的轻微扰动，避免每帧重新生成星点和波纹。 */
float noise(const int n) {
  auto x = static_cast<unsigned>(n) * 1664525u + 1013904223u;
  x = (x ^ (x >> 15)) * 2246822519u;
  return (x & 65535) * (1.f / 65535.f);
}

/** 每个点单独缓存几何，位置和着色不影响细分。 */
class Star {
public:
  void draw(Canvas *c, const float x, const float y, const float size, const Color ink) {
    c->save();
    c->translate(x, y);
    c->scale(size, size);
    c->draw_path(path_, PaintDesc { .color = ink });
    c->restore();
  }

private:
  CachedPath path_ {
    PathBuilder()
      .move_to(0, -1)
      .line_to(.21f, -.21f)
      .line_to(.75f, 0)
      .line_to(.21f, .21f)
      .line_to(0, 1)
      .line_to(-.21f, .21f)
      .line_to(-.75f, 0)
      .line_to(-.21f, -.21f)
      .close()
      .detach()
  };
};

struct Illustration {
  float width = 0;
  float height = 0;
  std::array<CachedPath, 6> layers;
  std::array<Star, 3> stars;
};

void draw_sunset(Canvas *c, float w, float h, float t, Illustration &art) {
  const bool refresh = w != art.width || h != art.height;
  art.width = w;
  art.height = h;
  static const auto sky = dusk_sky();
  c->draw_image_rect(sky, Rect::make_xywh(0, 0, w, h));
  const float horizon = h * .634f;
  const float x = w * .769f - t * 6.f;
  const float y = h * (.484f - t * .038f);
  const float radius = std::min(w * .119f, h * .237f);
  for (int i = 0; i < 40; ++i) {
    c->draw_circle(
      w * noise(i),
      h * noise(i + 80) * .46f,
      .4f + noise(100 + i) * .65f,
      PaintDesc { .color = with_alpha(0xffffeac9, static_cast<Channel>(38 + noise(i + 10) * 128)) }
    );
  }
  for (int i = 0; i < 6; ++i) {
    c->draw_circle(x, y, radius * (1.11f + i * .19f), PaintDesc { .color = 0x11ffdeb0 });
  }
  c->draw_circle(x, y, radius, PaintDesc { .color = 0xffffe3ad });
  constexpr std::array<Color, 4> ridges { 0xffe28177, 0xffb85a70, 0xff894365, 0xff5e365b };
  for (int i = 0; i < 4; ++i) {
    auto &ridge = art.layers[i];
    if (refresh) {
      PathBuilder path;
      path.move_to(0, horizon + 5.f);
      for (int k = 0; k <= 152; ++k) {
        const float u = k / 152.f;
        const float f = std::abs(u - .769f);
        const float m =
          (.42f + .27f * std::sin(u * 19.f + i * 4.6f) + .15f * std::sin(u * 49.f + i)
           + .08f * std::sin(u * 102.f + i * 1.3f) + .1f * noise(k + 19 * i));
        // 左侧标题区避开高对比的山峰，窄窗口留出更多安全区。
        const float open = std::clamp((u * w - 188.f) / std::min(w * .23f, 148.f), 0.f, 1.f);
        const float strength = .19f + .81f * open * open * (3.f - 2.f * open);
        const float d = (.71f - i * .133f) * strength * std::min(.61f, f * 2.6f + .075f) * m;
        path.line_to(u * w, horizon - h * (d + .017f * (3 - i)));
      }
      path.line_to(w, horizon + 5.f).close();
      ridge.reset(path.detach());
    }
    c->save();
    c->translate(0.f, t * (i - 2) * 1.5f);
    c->draw_path(ridge, PaintDesc { .color = ridges[i] });
    c->restore();
  }
  static const auto sea = texture(240, 80, [](float u, float v) {
    auto ink = lerp_premul(0xff985476, 0xff312a52, std::sqrt(v));
    return lerp_premul(ink, 0xffe58973, glow((u - .76f) * 5.2f, v * 2.55f));
  });
  c->draw_image_rect(sea, Rect::make_xywh(0, horizon, w, h - horizon));
  for (int i = 0; i < 112; ++i) {
    const float u = noise(i + 300);
    const float v = noise(i + 500);
    const float base = w * u;
    const float top = horizon + h * .36f * v;
    c->draw_line(
      base,
      top,
      base + w * (.012f + noise(i) * .094f),
      top,
      PaintDesc { .color = i % 2 ? 0x28ffc09cU : 0x1f211835U, .stroke_width = .6f + v * .9f }
    );
  }
  for (int i = 0; i < 50; ++i) {
    float v = (i + .3f) * .02f;
    float dx = radius * (1.f - v * .69f) * (.05f + .75f * noise(i + 16));
    float cx = x + radius * (.35f * std::sin(i * 7.74f + t * 2.f) + .23f * noise(i));
    float top = horizon + v * h * .346f;
    c->draw_line(
      cx - dx,
      top,
      cx + dx,
      top,
      PaintDesc { .color = with_alpha_f(0xffffdfa2, .74f * (1.f - v)),
                  .stroke_width = .7f + noise(i) * 1.1f }
    );
  }
  // 左侧留给 Vue 标题，利用逐渐收窄的前景山脊增加层次。
  for (int i = 0; i < 2; ++i) {
    auto &foreground = art.layers[4 + i];
    if (refresh) {
      PathBuilder path;
      path.move_to(0, h - 18.f);
      for (int k = 0; k <= 90; ++k) {
        const float u = k / 90.f;
        const float f = std::pow(std::max(0.f, 1.f - u * 1.46f - i * .15f), 1.4f);
        const float z = f * (.7f + .07f * std::sin(24.f * u + i * 8.f) + .028f * noise(k + 70 * i));
        path.line_to(w * u, std::min(h, h * (1.03f - z + .04f * i)));
      }
      path.line_to(w, h).line_to(18.f, h).quad_to(0.f, h, 0.f, h - 18.f).close();
      foreground.reset(path.detach());
    }
    c->draw_path(foreground, PaintDesc { .color = i ? 0xff432846U : 0xff603454U });
  }
  // 地平线远处的飞鸟。
  for (int i = 0; i < 6; ++i) {
    const float cx = w * (.57f + noise(i + 60) * .131f) + t * h * .046f;
    const float cy = h * (.17f + noise(i + 85) * .22f) - t * h * .018f;
    const float d = h * (.011f + .014f * noise(i + 4));
    c->draw_line(
      cx - d * 1.4f, cy - d * .47f, cx, cy, PaintDesc { .color = 0xc0533554, .stroke_width = 1.1f }
    );
    c->draw_line(
      cx, cy, cx + d * .88f, cy - d * .76f, PaintDesc { .color = 0xc0533554, .stroke_width = 1.1f }
    );
  }
  art.stars[0].draw(c, w * .427f, h * .19f, 4.f + t, 0xbbfff8da);
  art.stars[1].draw(c, w * .922f, h * .25f, 6.f - t, 0xbbfff8da);
}

/** 将播放页的轨道和光点延续到刷歌与推荐封套。 */
void orbit(Canvas *c, float x, float y, float r, float degrees, float phase, Color color) {
  c->save();
  c->translate(x, y);
  c->rotate(degrees);
  const float ry = r * .53f;
  c->draw_oval(
    Rect::make_xywh(-r, -ry, 2 * r, 2 * ry),
    PaintDesc { .color = with_alpha(color, 99), .stroke_width = 1.f, .style = PaintStyle::Stroke }
  );
  const float px = r * std::cos(phase), py = ry * std::sin(phase);
  c->draw_circle(px, py, 6.f, PaintDesc { .color = with_alpha(color, 44) });
  c->draw_circle(px, py, 2.4f, PaintDesc { .color = color });
  c->restore();
}

void draw_mix(Canvas *c, float w, float h, float t, Illustration &art) {
  static const auto plum = texture(144, 96, [](float x, float y) {
    auto a = lerp_premul(0xff32295a, 0xff7854a2, glow((x - .81f) * 1.7f, (y - .44f) * 1.2f));
    return lerp_premul(a, 0xffd3869e, glow((x - 1.f) * 2.7f, (y - 1.32f) * 2.3f));
  });
  c->draw_image_rect(plum, Rect::make_xywh(0, 0, w, h));
  const float r = std::min(h * .408f, w * .147f);
  const float x = w * .785f;
  const float y = h * .528f;
  c->save();
  c->translate(x, y);
  c->rotate(-19.f + t * 21.f);
  c->draw_circle(0, 3, r, PaintDesc { .color = 0x55240f36 });
  c->draw_circle(0, 0, r, PaintDesc { .color = 0xff241e40 });
  for (int i = 0; i < 14; ++i) {
    c->draw_circle(
      0,
      0,
      r * (.4f + .044f * i),
      PaintDesc { .color = i % 3 == 0 ? 0x805e467eU : 0x60775a93U,
                  .stroke_width = .85f,
                  .style = PaintStyle::Stroke }
    );
  }
  for (int i = 0; i < 2; ++i) {
    PathBuilder path;
    path.move_to(0, 0).line_to(-r * .38f, -r * .91f).line_to(r * .27f, -r * .96f).close();
    c->draw_path(path.detach(), PaintDesc { .color = 0x24efdafb });
    c->rotate(180.f);
  }
  c->draw_circle(0, 0, r * .385f, PaintDesc { .color = 0xfff7a58e });
  c->draw_circle(0, 0, r * .24f, PaintDesc { .color = 0xffffcf9f });
  c->draw_circle(0, 0, r * .062f, PaintDesc { .color = 0xff4e3168 });
  c->restore();
  orbit(c, x, y, r * 1.53f, -25.f, 3.32f + t * 1.14f, 0xffffc1b2);
  art.stars[2].draw(c, x + r * .77f, y - r * .69f, r * .135f, 0xffffe8ce);
  art.stars[0].draw(c, x - r * 1.28f, y + r * .63f, 5.1f + t, 0xccffebeb);
  art.stars[1].draw(c, x - r * .86f, y - r * .88f, 3.2f + t, 0xaae5f6ff);
}

/** 与首页插画共用椭圆线和星点。仅请求进行中的加载提示持续申请帧。 */
class Orbit final : public ui::Widget {
public:
  explicit Orbit(Widget *parent) : Widget(parent) {
    set_hit_test_mode(ui::HitTestMode::Ignore);
  }

  void set_large(const bool value) {
    large_ = value;
    request_repaint();
  }

  void set_loading(const bool value) {
    loading_ = value && !ui::style::prefers_reduced_motion();
    request_repaint();
  }

  void paint(Canvas *c) override {
    const float x = width() * .5f, y = height() * .5f;
    if (x <= 0 || y <= 0) return;
    const float r = large_ ? std::min({ x * .91f, y * 1.54f, 331.f }) : std::min(82.f, y * 1.42f);
    if (large_ && r < std::min({ x, y, 200.f }) * 1.03f) return;
    float phase = 0.f;
    if (loading_) {
      phase = static_cast<float>(profiling::frame_clock.now % 2000000ULL) * .000003141593f;
      if (auto *host = attached_window()) host->request_animation_frame();
    }
    const auto &colors = ui::theme::theme().colors;
    const auto secondary = library().dark.get() ? 0xffa4c7ffu : 0xff7563abu;
    orbit(c, x, y, r, -18.f, 3.39f + phase, colors.accent);
    orbit(c, x, y, r * .96f, 19.f, .15f - phase, secondary);
    stars_[0].draw(c, x - r * .82f, y - r * .41f, 4.5f, colors.accent);
    stars_[1].draw(c, x + r * .78f, y - r * .49f, 5.8f, secondary);
    if (!large_) {
      c->draw_circle(x, y, r * .45f, PaintDesc { .color = colors.surface_solid });
      c->draw_circle(x, y, r * .45f, PaintDesc { .color = with_alpha(colors.accent, 30) });
      c->draw_circle(
        x,
        y,
        r * .45f,
        PaintDesc {
          .color = with_alpha(colors.accent, 84), .stroke_width = 1.f, .style = PaintStyle::Stroke }
      );
    }
  }

private:
  std::array<Star, 2> stars_;
  bool large_ = false;
  bool loading_ = false;
};

class Scenery final : public ui::MouseWidget {
public:
  explicit Scenery(Widget *parent) : MouseWidget(parent) {
  }

  void set_scene(const std::string &value) {
    scene_ = value;
    request_repaint();
  }

  void paint(Canvas *canvas) override {
    const auto w = width(), h = height();
    if (w <= 0 || h <= 0) return;
    canvas->save();
    canvas->clip_rrect(RRect::make_rect_xy(local_bounds(), 18.f, 18.f));
    if (scene_ == "daily")
      draw_sunset(canvas, w, h, hover_, art_);
    else
      draw_mix(canvas, w, h, hover_, art_);
    canvas->restore();
  }

protected:
  void on_mouse_enter(float, float) override {
    if (ui::style::prefers_reduced_motion()) return;
    start_animation(hover_, 1.f, 560.f, &hover_, CubicBezier::EaseOut());
  }

  void on_mouse_leave(float, float) override {
    if (ui::style::prefers_reduced_motion()) return;
    start_animation(hover_, 0.f, 490.f, &hover_, CubicBezier::EaseOut());
  }

private:
  Illustration art_;
  std::string scene_;
  float hover_ = 0;
};

} // namespace music

export namespace music {

ui::dsl::Create Backdrop() {
  return ui::dsl::Component<Background>().take();
}

ui::dsl::Create OrbitArt(ui::Expression<bool> large, ui::Expression<bool> loading) {
  return ui::dsl::Component<Orbit>()
    .property<&Orbit::set_large>(large)
    .property<&Orbit::set_loading>(loading)
    .take();
}

ui::dsl::Create Scene(ui::Expression<std::string> name) {
  return ui::dsl::Component<Scenery>().property<&Scenery::set_scene>(name).take();
}

} // namespace music
