export module pages:album_palette;

import std;
import yuri.graphics;

using namespace yuri::graphics;

namespace pages {

/** 整个播放页共用的专辑配色，深色留给背景，高亮色用在频谱和光轨。 */
export struct AlbumPalette {
  Color base = 0xff191324;                                            // 背景底色
  std::array<Color, 3> lights { 0xff973554, 0xff4a448b, 0xffdc784f }; // 日落封面的暮色
  std::array<Color, 5> spectrum {
    0xffff9079,
    0xffffcb92,
    0xffffa0ac,
    0xffdb9af7,
    0xffa7abff
  }; // 从低频到高频的五个色标

  /**
   * 在封面的低分辨率纹理中统计相邻色相的覆盖率。
   * @param image 已解码的专辑封面
   */
  static AlbumPalette extract(const ImagePtr &image);

  /**
   * 在相邻色标间连续插值。
   * @param t 从低频到高频的归一化位置
   */
  [[nodiscard]] Color wave(float t) const;
};

/** 相邻色相按覆盖率投票，防止一小块高饱和文字主导整张专辑。 */
struct HueBin {
  float weight = 0.f; // 颜色得分
  float x = 0.f;      // 色相向量横坐标
  float y = 0.f;      // 色相向量纵坐标
  float chroma = 0.f; // 色彩强度加权总和
  float light = 0.f;  // 亮度加权总和
};

constexpr float kCircle = 2.f * std::numbers::pi_v<float>; // 完整色相环

/**
 * 用颜色在对色平面上的角度还原 RGB，独立控制最大通道亮度与饱和度。
 * @param hue 色相弧度
 * @param saturation 饱和度
 * @param value 最大通道值
 */
Color tone(const float hue, const float saturation, const float value) {
  const auto r = std::cos(hue);
  const auto g = std::cos(hue - kCircle / 3.f);
  const auto b = std::cos(hue + kCircle / 3.f);
  const auto low = std::min({ r, g, b });
  const auto high = std::max({ r, g, b });
  const auto channel = [&](const float c) {
    return static_cast<Channel>(std::round(value * (1.f - saturation * (high - c) / (high - low))));
  };
  return from_argb(255, channel(r), channel(g), channel(b));
}

AlbumPalette AlbumPalette::extract(const ImagePtr &image) {
  if (!image) return {};
  const auto pixels = image->level(image->level_count() > 6 ? image->level_count() - 6 : 0);
  constexpr int kBins = 24; // 色相区间数
  std::array<HueBin, kBins> bins {};
  float total = 0.f;
  float samples = 0.f;
  for (std::size_t p = 0; p + 3 < pixels.size(); p += 4) {
    const float alpha = pixels[p + 3];
    if (alpha < 160.f) continue;
    const float r = pixels[p] / alpha;
    const float g = pixels[p + 1] / alpha;
    const float b = pixels[p + 2] / alpha;
    const auto chroma = std::max({ r, g, b }) - std::min({ r, g, b });
    const auto light = r * .21f + g * .72f + b * .07f;
    samples += 1.f;
    if (chroma < .035f) continue;
    // 白边、暗部压缩噪声和半透明像素对主色的影响较小。
    const auto weight = std::sqrt(chroma) * (.25f + 3.f * light * (1.f - light)) * (alpha / 255.f);
    const auto hue = std::atan2(1.73205f * (g - b), 2.f * r - g - b);
    const auto position = (hue / kCircle + 1.f) * kBins;
    const auto index = static_cast<int>(position);
    const auto fraction = position - index;
    for (int j = 0; j < 2; ++j) {
      auto &bin = bins[(index + j) % kBins];
      const auto w = weight * (j ? fraction : 1.f - fraction);
      bin.weight += w;
      bin.x += w * std::cos(hue);
      bin.y += w * std::sin(hue);
      bin.chroma += w * chroma;
      bin.light += w * light;
    }
    total += weight;
  }

  if (samples == 0.f) return {};
  if (total < samples * .009f) {
    // 黑白专辑保留银灰色调，给频谱的冷暖两端留一点颜色。
    return {
      0xff10141b,
      { 0xff455368, 0xff675f59, 0xff788196 },
      {
        0xff88b8ed,
        0xffbae1f5,
        0xfff8f8f3,
        0xffffdfbc,
        0xffdeab9f,
      },
    };
  }
  const auto &main = *std::ranges::max_element(bins, {}, &HueBin::weight);
  const auto primary = std::atan2(main.y, main.x);
  float secondary = primary + .52f;
  float best = 0.f;
  for (const auto &bin : bins) {
    if (bin.weight < total * .024f) continue;
    const auto angle = std::atan2(bin.y, bin.x);
    const auto distance = 1.f - std::cos(angle - primary);
    if (distance < .09f) continue;
    const auto score = bin.weight * std::sqrt(distance);
    if (score > best) {
      secondary = angle;
      best = score;
    }
  }

  // 同色系封面采用邻近色，跨度很大的配色用较浅的中间色连接。
  const auto span = std::remainder(secondary - primary, kCircle);
  const auto sign = std::copysign(1.f, span);
  const auto chroma = main.chroma / main.weight;
  const auto saturation = std::clamp(.38f + chroma * .92f, .42f, .91f);
  const auto light = main.light / main.weight;
  const auto hue = primary - sign * .29f;
  const auto accent = secondary + sign * .08f;
  // 第三色优先取封面里区别于两端的色块，双色封面用较浅的过渡色。
  auto bridge = primary + span * .45f;
  float depth = .32f;
  float contrast = 0.f;
  for (const auto &bin : bins) {
    if (bin.weight < total * .04f) continue;
    const auto angle = std::atan2(bin.y, bin.x);
    const auto distance = 1.f - std::max(std::cos(angle - primary), std::cos(angle - secondary));
    if (distance < .16f || distance * bin.weight <= contrast) continue;
    contrast = distance * bin.weight;
    bridge = angle;
    depth = .62f;
  }
  return {
    tone(primary, saturation * .7f, 25.f + 13.f * light),
    { tone(primary, saturation, 132.f + 53.f * light),
      tone(secondary, saturation * .9f, 155.f + 35.f * light),
      tone(contrast > 0.f ? bridge : hue, saturation, 121.f + 38.f * light) },
    {
      tone(hue, saturation * .91f, 255.f),
      tone(primary, saturation * .69f, 255.f),
      tone(bridge, saturation * depth, 255.f),
      tone(secondary, saturation * .59f, 255.f),
      tone(accent, saturation * .82f, 255.f),
    },
  };
}

Color AlbumPalette::wave(const float t) const {
  const auto x = std::clamp(t, 0.f, 1.f) * (spectrum.size() - 1);
  const auto i = std::min(static_cast<std::size_t>(x), spectrum.size() - 2);
  return lerp_premul(spectrum[i], spectrum[i + 1], x - i);
}

} // namespace pages
