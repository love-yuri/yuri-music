export module pages:capsule_spectrum;

import std;
import player;
import yuri.core;
import yuri.graphics;
import yuri.ui;
import :album_palette;

using namespace yuri;
using namespace graphics;
using namespace ui;
using ui::render::PaintDesc;

namespace pages {

/** 实时胶囊频谱。频带和弹簧参数参考 apple-like-waves，授权见 resources/licenses。 */
export class CapsuleSpectrum final {
public:
  /** 切歌或跳转后清除瞬态历史。 */
  void reset();

  /**
   * 将各频段绘制在时间轴上，已播放部分增加亮度。
   * @param canvas 目标画布
   * @param bounds 时间轴边界
   * @param palette 专辑色板
   * @param ratio 播放进度
   * @param emphasis 悬停和拖动时星轨的展开程度
   * @return 暂停后频谱或星轨是否仍需绘制过渡动画
   */
  bool draw(
    Canvas *canvas,
    const Rect &bounds,
    const AlbumPalette &palette,
    float ratio,
    float emphasis
  );

private:
  struct Band {
    /**
     * 对当前频段做能量压缩、噪声门控和起音增强。
     * @param bins 频段内的幅度谱
     * @param dt 距上一帧的秒数
     */
    float target(std::span<const float> bins, float dt);

    float previous = 0.f; // 上一帧能量
    float older = 0.f;    // 前两帧能量
    float slow = 0.f;     // 慢速跟随的环境电平
    float value = 0.f;    // 胶囊高度比例
    float velocity = 0.f; // 高度变化速度
  };

  /**
   * 依据采样率划分对数频段，每段至少包含一个 FFT 频点。
   * @param count 胶囊数量
   * @param rate 采样率（Hz）
   */
  void configure(int count, unsigned rate);

  static constexpr int kMaxBands = 120;     // 最大并列胶囊数
  std::array<Band, kMaxBands> bands_ {};    // 各频段的独立运动状态
  std::array<int, kMaxBands + 1> edges_ {}; // FFT 下标区间
  std::uint64_t last_frame_ = 0;            // 上一帧时刻（微秒）
  float phase_ = 0.f;                       // 环绕角度，跳转时保持连续
  float emphasis_ = 0.f;                    // 当前星轨展开程度
  int count_ = 0;                           // 当前使用的频段数
  unsigned rate_ = 0;                       // 已完成分段的采样率
};

/**
 * 两条星轨沿用封面上的倾角，中心的四芒星始终对准实际播放位置。
 * @param canvas 以播放位置为原点的画布
 * @param palette 专辑色板
 * @param tint 播放位置对应的频谱颜色
 * @param radius 外轨道半径
 * @param phase 环绕角度
 */
void draw_playhead(
  Canvas *canvas,
  const AlbumPalette &palette,
  const Color tint,
  const float radius,
  const float phase
) {
  const auto pulse = 1.f + .065f * std::sin(phase * 3.f);
  for (int i = 8; i > 0; --i) {
    const float t = i / 8.f;
    canvas->draw_circle(
      0.f,
      0.f,
      radius * pulse * t,
      PaintDesc { .color = with_alpha_f(tint, .17f * (1.f - t * .92f)) }
    );
  }

  for (int i = 0; i < 2; ++i) {
    canvas->save();
    canvas->rotate((i ? 49.f : -32.f) + 6.f * std::sin(phase));
    const auto rx = radius * (i ? .91f : 1.f);
    const auto ry = radius * (i ? .64f : .58f);
    const auto ink = palette.spectrum[i ? 1 : 3];
    canvas->draw_oval(
      Rect::make_xywh(-rx, -ry, 2.f * rx, 2.f * ry),
      PaintDesc {
        .color = with_alpha(ink, i ? 105 : 150), .stroke_width = .9f, .style = PaintStyle::Stroke }
    );
    // 三颗星保持错位，同向绕行，近侧稍亮。
    for (int j = 0; j < (i ? 1 : 2); ++j) {
      const auto t = phase + (i ? .18f : j * std::numbers::pi_v<float>);
      const auto depth = std::sin(t);
      const auto x = rx * std::cos(t);
      const auto y = ry * depth;
      const auto size = (j ? 1.45f : 2.1f) + .32f * depth;
      const auto color = lerp_premul(ink, colors::white, .42f + .24f * depth);
      canvas->draw_circle(x, y, size * 2.15f, PaintDesc { .color = with_alpha(ink, 52) });
      canvas->draw_circle(x, y, size, PaintDesc { .color = color });
    }
    canvas->restore();
  }

  static const auto star =
    PathBuilder()
      .move_to(0.f, -9.f)
      .cubic_to(1.1f, -2.6f, 2.f, -1.6f, 8.f, 0.f)
      .cubic_to(2.f, 1.6f, 1.1f, 2.6f, 0.f, 9.f)
      .cubic_to(-1.1f, 2.6f, -2.f, 1.6f, -8.f, 0.f)
      .cubic_to(-2.f, -1.6f, -1.1f, -2.6f, 0.f, -9.f)
      .close()
      .detach(); // 中心星芒
  const auto scale = radius * pulse / 18.f;
  canvas->scale(scale, scale);
  canvas->draw_path(star, PaintDesc { .color = colors::white });
}

void CapsuleSpectrum::reset() {
  bands_ = {};
  last_frame_ = 0;
}

void CapsuleSpectrum::configure(const int count, const unsigned rate) {
  count_ = count;
  rate_ = rate;
  const auto hz = static_cast<float>(rate) / 2048.f;
  const auto top = std::min(10000.f, rate * .5f);
  edges_[0] = 1;
  for (int i = 1; i <= count; ++i) {
    const auto u = static_cast<float>(i) / count;
    // 细分到上百根音柱时补入线性分量，避免中低频挤成一团。
    const auto edge = std::lerp(45.f * std::pow(top / 45.f, u), top * u, .19f);
    edges_[i] =
      std::clamp(static_cast<int>(std::round(edge / hz)), edges_[i - 1] + 1, 1024 - count + i);
  }
  reset();
}

float CapsuleSpectrum::Band::target(const std::span<const float> bins, const float dt) {
  float power = 0.f;
  for (const auto magnitude : bins) power += magnitude * magnitude;
  // BASS 已完成加窗和归一化，按频带宽度补偿后压缩响度。
  const auto energy = std::pow(power / std::sqrt(static_cast<float>(bins.size())), .25f);
  const auto level = 1.f - std::exp(-4.5f * std::max(0.f, energy - .011f));
  const auto reference = .5f * level + .3f * previous + .2f * older;
  older = previous;
  previous = level;
  slow = std::lerp(slow, level, 1.f - std::exp(-dt / .8f));
  const auto onset = std::max(0.f, level - reference);
  const auto gate = std::clamp(1.f - slow / .35f, 0.f, 1.f);
  const auto boost = (1.05f + 2.6f * gate) * std::clamp((onset - .01f) / .05f, 0.f, 1.f);
  return std::min(1.f, level + onset * boost);
}

bool CapsuleSpectrum::draw(
  Canvas *canvas,
  const Rect &bounds,
  const AlbumPalette &palette,
  const float ratio,
  const float emphasis
) {
  if (bounds.is_empty()) return false;
  const auto &audio = player::bass24_player();
  const bool playing = audio.state() == player::PlaybackState::playing;
  const int count = std::clamp(static_cast<int>(bounds.width() / 7.f), 6, kMaxBands);
  const auto rate = audio.sample_rate();
  if (playing && rate && (count != count_ || rate != rate_)) configure(count, rate);

  const auto now = profiling::frame_clock.now;
  const auto dt =
    last_frame_ ? std::min(.08f, static_cast<float>(now - last_frame_) * .000001f) : 1.f / 60.f;
  last_frame_ = now;
  // 使用帧间隔推动星轨，暂停时停在原处，拖动只改变中心坐标和大小。
  if (playing) phase_ = std::fmod(phase_ + dt * .79f, 2.f * std::numbers::pi_v<float>);
  emphasis_ = std::lerp(emphasis_, emphasis, 1.f - std::exp(-dt * 15.f));
  if (std::abs(emphasis_ - emphasis) < .002f) emphasis_ = emphasis;
  const auto radius = std::clamp(bounds.height() * .4f, 12.f, 18.f) * (1.f + .2f * emphasis_);
  const auto center = bounds.left + ratio * bounds.width();
  const auto bins = playing ? audio.spectrum() : std::array<float, 1024> {};
  const float pitch = bounds.width() / count;
  const float omega = playing ? 27.54f : 15.f;
  const float damping = playing ? .83f : 1.f;
  // 将低帧率时的长时间步拆开，避免暂停和窗口恢复时弹簧发散。
  const int steps = std::max(1, static_cast<int>(std::ceil(dt * 180.f)));
  const float step = dt / steps;
  bool moving = emphasis_ != emphasis;
  for (int i = 0; i < count; ++i) {
    auto &band = bands_[i];
    const auto goal =
      playing && rate ?
        band.target(std::span(bins).subspan(edges_[i], edges_[i + 1] - edges_[i]), dt) :
        0.f;
    for (int j = 0; j < steps; ++j) {
      band.velocity +=
        (omega * omega * (goal - band.value) - 2.f * damping * omega * band.velocity) * step;
      band.value += band.velocity * step;
    }
    const auto amount = std::clamp(band.value, 0.f, 1.f);
    moving |= amount > .002f || std::abs(band.velocity) > .02f;
    const float w = pitch * .55f * (1.f + .145f * amount);
    const auto t = (i + .5f) / count;
    const auto x = bounds.left + t * bounds.width();
    // 星轨经过时让相邻音柱逐渐收短、淡出，不打断频段本身的弹簧运动。
    const auto d = std::clamp(std::abs(x - center) / radius - .88f, 0.f, 1.f);
    if (d == 0.f) continue;
    const auto fade = d * d * (3.f - 2.f * d);
    const float h = std::lerp(w, bounds.height(), amount * fade);
    const auto bar = Rect::make_xywh(x - w * .5f, bounds.center_y() - h * .5f, w, h);
    // 响度只轻推色带，避免各频段颜色独立跳变。
    const auto tint = palette.wave(t + .035f * amount * std::sin(t * std::numbers::pi_v<float>));
    // 通过播放头后变亮，保留未播放一侧的专辑颜色和弱音细节。
    const auto played = std::clamp((ratio - t) * count + .5f, 0.f, 1.f);
    const auto color = lerp_premul(tint, colors::white, .29f * played + .065f * amount);
    const auto alpha = std::lerp(.73f + amount * .16f, .98f, played);
    canvas->draw_round_rect(
      bar, w * .5f, w * .5f, PaintDesc { .color = with_alpha_f(color, alpha * fade) }
    );
  }
  canvas->save();
  canvas->translate(center, bounds.center_y());
  draw_playhead(canvas, palette, palette.wave(ratio), radius, phase_);
  canvas->restore();
  return !playing && moving;
}

} // namespace pages
