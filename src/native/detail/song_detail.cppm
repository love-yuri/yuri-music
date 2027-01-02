export module pages:song_detail;

import std;
import models;
import player;
import yuri.core;
import yuri.graphics;
import yuri.ui;
import :song_lyrics;
import :detail_controls;
import :detail_style;
import :album_palette;

using namespace yuri;
using namespace graphics;
using namespace ui;
using namespace ui::animation;
using ui::layout::Alignment;
using ui::render::PaintDesc;

namespace pages {

/** 详情页独立占用整个内容区，只与普通播放栏共享封面和播放器状态。 */
export class SongDetailPage final : public Widget {
public:
  /**
   * 创建当前播放页。
   * @param parent 主窗口页面容器
   * @param title_height 自绘标题栏占用的高度
   * @param cover 播放栏已解码的专辑封面
   */
  SongDetailPage(Widget *parent, float title_height, Property<ImagePtr> &cover);

  static constexpr Color kBackground = 0xff151625; // 沉浸页和入场动画的共同底色
  Signal<> lyrics_clicked;                         // 切换桌面歌词

  /** 每次打开时重新同步歌曲和播放进度。 */
  void open();

  /**
   * 同步桌面歌词窗口的显示状态。
   * @param active 是否开启
   */
  void set_lyrics_active(bool active) const;

  /** 宽窗口左右并排，窄窗口将封面移到歌词上方。 */
  void layout_children() override;

  /**
   * 绘制流动色彩、封面和歌曲信息。
   * @param canvas 目标画布
   */
  void paint(Canvas *canvas) override;

private:
  /**
   * 页面可见时加载新歌，隐藏时不发起歌词请求。
   * @param song 当前歌曲
   */
  void on_song_changed(const std::shared_ptr<const SongInfo> &song);

  /**
   * 从封面生成背景纹理和时间轴色标。
   * @param image 播放栏封面
   */
  void set_cover(const ImagePtr &image);

  /**
   * 平移封面色场，切换专辑时交叉淡化背景。
   * @param canvas 目标画布
   */
  void draw_background(Canvas *canvas);

  SongLyrics *lyrics_;           // 随时间滚动的歌词
  DetailControls *controls_;     // 封面下方的播放控件
  float title_height_;           // 窗口标题栏高度
  render::RenderText title_;     // 歌名
  render::RenderText artist_;    // 歌手和专辑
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

SongDetailPage::SongDetailPage(
  Widget *parent,
  const float title_height,
  Property<ImagePtr> &cover
) :
  Widget(parent), lyrics_(new SongLyrics(this)), controls_(new DetailControls(this)),
  title_height_(title_height) {
  title_.set_alignment(Alignment::CenterLeft);
  title_.set_color(colors::white);
  artist_.set_alignment(Alignment::CenterLeft);
  artist_.set_color(0xbfffffff);
  forwarded_signal(controls_->lyrics_clicked, lyrics_clicked);
  bind(cover, [this](const ImagePtr &image) {
    set_cover(image);
  });
  auto &audio = player::bass24_player();
  connect<&SongDetailPage::on_song_changed>(audio.song_changed);
  connect(audio.state_changed, [this](const player::PlaybackState state) {
    if (!visible()) return;
    if (state == player::PlaybackState::fetching) {
      title_.set_text("正在加载歌曲…");
      artist_.set_text("");
      lyrics_->set_visible(false);
    } else if (!lyrics_->visible()) {
      open();
    }
    const float target = state == player::PlaybackState::playing ? 1.f : .92f;
    start_animation(scale_, target, 430.f, &scale_, CubicBezier::EaseOut());
    request_repaint();
  });
}

void SongDetailPage::open() {
  const auto &audio = player::bass24_player();
  on_song_changed(audio.current_song());
  scale_ = .88f;
  const float target = audio.state() == player::PlaybackState::playing ? 1.f : .92f;
  start_animation(scale_, target, 550.f, &scale_, CubicBezier::EaseOut());
}

void SongDetailPage::set_lyrics_active(const bool active) const {
  controls_->set_lyrics_active(active);
}

void SongDetailPage::on_song_changed(const std::shared_ptr<const SongInfo> &song) {
  if (!visible() || !song) return;
  title_.set_text(song->title);
  auto subtitle = song->artist;
  if (!song->album_name.empty()) {
    if (!subtitle.empty()) subtitle += "  ·  ";
    subtitle += song->album_name;
  }
  artist_.set_text(subtitle);
  lyrics_->set_visible(true);
  lyrics_->show_song(song->mid);
  mark_layout_dirty();
}

void SongDetailPage::set_cover(const ImagePtr &image) {
  // 快速切歌会先收到空封面再收到新图，仍从当前最清晰的一张淡出。
  if (!visible() || !previous_backdrop_ || cover_alpha_ >= .5f) {
    previous_ = palette_;
    previous_cover_ = cover_;
    previous_backdrop_ = backdrop_;
  }
  cover_ = image;
  palette_ = AlbumPalette::extract(image);
  backdrop_ = make_backdrop(palette_);
  animation_manager->cancel(&cover_alpha_);
  cover_alpha_ = 1.f;
  if (visible() && previous_backdrop_) {
    cover_alpha_ = 0.f;
    start_animation(0.f, 1.f, 620.f, &cover_alpha_, CubicBezier::EaseInOut());
  } else {
    previous_backdrop_.reset();
    previous_cover_.reset();
  }
  request_repaint();
}

void SongDetailPage::layout_children() {
  const float w = std::min(width(), 1580.f);
  const float left = (width() - w) * .5f;
  const auto pad = w * .055f;
  const auto h = std::max(0.f, height() - 40.f);
  compact_ = w < 680.f || h < 320.f;
  const auto controls_h = std::clamp(h * .217f, 102.f, 160.f);
  const auto bottom = height() - controls_h - std::clamp(h * .04f, 10.f, 40.f);
  controls_->set_compact(compact_);
  controls_->set_geometry(left + pad, bottom, w - 2.f * pad, controls_h);
  const auto size = compact_ ? 19.f : std::clamp(std::round(w * .026f), 21.f, 32.f);
  const auto info_h = std::min(controls_h * .57f, size * 2.42f);
  Rect info;
  if (!compact_) {
    const auto stage = bottom - title_height_;
    const auto side = std::min(w * .346f, stage * .68f);
    const auto cx = left + w * .249f;
    const auto cy = title_height_ + stage * .495f;
    sleeve_ = Rect::make_xywh(cx - side * .5f, cy - side * .5f, side, side);
    const auto buttons = controls_->button_row();
    info = Rect::make_xywh(
      left + pad, bottom + buttons.center_y() - info_h * .5f, buttons.left - 24.f, info_h
    );
    lyrics_->set_geometry(left + w * .46f, title_height_, w * .52f, stage);
  } else {
    const auto side = std::min({ w * .23f, h * .17f, 126.f });
    sleeve_ = Rect::make_xywh(left + pad, 44.f, side, side);
    const auto start = sleeve_.right + 16.f;
    info = Rect::make_xywh(
      start, sleeve_.center_y() - info_h * .5f, std::max(0.f, left + w - start - pad), info_h
    );
    const auto top = sleeve_.bottom + 6.f;
    const auto inset = std::max(0.f, pad - 14.f);
    lyrics_->set_geometry(left + inset, top, w - 2.f * inset, std::max(0.f, bottom - top));
  }
  title_.set_font(detail_font(size, true, title_.text()));
  title_.update(Rect::make_xywh(info.left, info.top, info.width(), info.height() * .54f));
  artist_.set_font(detail_font(std::round(size * .68f), false, artist_.text()));
  artist_.update(
    Rect::make_xywh(info.left, info.top + info.height() * .56f, info.width(), info.height() * .44f)
  );
  Widget::layout_children();
}

void SongDetailPage::draw_background(Canvas *canvas) {
  const auto now = profiling::frame_clock.now;
  if (player::bass24_player().state() == player::PlaybackState::playing) {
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
  controls_->set_palette(colors);
  if (!compact_ && !sleeve_.is_empty()) draw_orbits(canvas, sleeve_, colors, phase_);
}

void SongDetailPage::paint(Canvas *canvas) {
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
  title_.draw(canvas);
  artist_.draw(canvas);
}

} // namespace pages
