export module lyric_layout;

import std;
import yuri.graphics;
import yuri.ui;

using namespace yuri;
using namespace graphics;

/** 桌面歌词和歌曲详情页共用的单句排版。 */
export struct LyricLayout {
  struct Row {
    TextBlobPtr blob; // 当前视觉行的全部字形
    Rect bounds;      // 相对基线的墨迹边界
    Point origin;     // 绘制时的基线原点

    /**
     * 按字形实际宽度绘制已唱和未唱部分。
     * @param canvas 目标画布
     * @param remaining 整句中尚待填色的字形数，返回时扣除当前行
     * @param pending 未唱部分颜色
     * @param sung 已唱部分颜色
     * @param feather 填色前沿的过渡宽度，桌面歌词保持清晰边界
     */
    void
    draw(Canvas *canvas, float &remaining, Color pending, Color sung, float feather = 0.f) const;
  };

  /**
   * 以 UTF-8 字符为单位换行并缓存字形。
   * @param text 歌词原文
   * @param size 正文字号
   * @param max_width 每行可用宽度
   * @param font 歌词所用字体
   */
  Size typeset(std::string_view text, float size, float max_width, Font font = font::bold_font());

  std::vector<Row> rows; // 同一句歌词折成的各行
  float row_height = 0;  // 单行高度
  std::size_t count = 0; // 可见字形总数，空格不占用演唱时间
};

/**
 * 找出一行能容纳的 UTF-8 字节数，优先在后半行的停顿处或词间换行。
 * @param text 尚未排版的正文
 * @param font 当前字体
 * @param max_width 正文最大宽度
 */
std::size_t row_length(const std::string_view text, const Font &font, const float max_width) {
  constexpr std::string_view kClosing = "，。！？、；：…）》」』”’.,!?;:)"; // 避免出现在行首的标点
  std::size_t preferred = 0;
  std::size_t previous = 0;
  float advance = 0;
  for (std::size_t i = 0; i < text.size();) {
    auto end = i + 1;
    while (end < text.size() && (text[end] & 0xc0) == 0x80) ++end;
    const auto character = text.substr(i, end - i);
    const bool closing = kClosing.contains(character);
    advance += font.measure_text(character);
    if (i > 0 && advance > max_width) {
      if (preferred > 0 && (preferred < i || !closing)) return preferred;
      // 没有合适的停顿时，把标点前面的字一起移到下一行。
      return closing && previous > 0 ? previous : i;
    }
    if (advance >= max_width * 0.5f && (closing || character == " ")) preferred = end;
    previous = i;
    i = end;
  }
  return text.size();
}

Size LyricLayout::typeset(
  const std::string_view text,
  const float size,
  const float max_width,
  Font font
) {
  font.set_size(size);
  font.set_hinting(false);
  font.set_subpixel(true);
  row_height = line_height(font);
  rows.clear();
  count = 0;
  float width = 0;
  const auto append = [&](const std::string_view part) {
    auto blob = TextBlob::make(part, font);
    if (!blob) return;
    const auto bounds = text_bounds(font, part);
    width = std::max(width, bounds.width());
    count += blob->glyphs().size();
    rows.push_back({ std::move(blob), bounds, {} });
  };

  if (measure_text_width(font, text) <= max_width) {
    append(text);
  } else {
    auto remaining = text;
    while (!remaining.empty()) {
      const auto length = row_length(remaining, font, max_width);
      append(remaining.substr(0, length));
      remaining.remove_prefix(length);
    }
  }
  return Size::make(width, row_height * static_cast<float>(rows.size()));
}

void LyricLayout::Row::draw(
  Canvas *canvas,
  float &remaining,
  const Color pending,
  const Color sung,
  const float feather
) const {
  if (remaining <= 0.f) {
    canvas->draw_text_blob(blob, origin.x, origin.y, ui::render::PaintDesc { .color = pending });
    return;
  }
  blob->ensure_fresh();
  const auto scale = canvas->total_matrix().scale_x;
  const auto &glyphs = blob->glyphs(0, scale);
  const auto length = static_cast<float>(glyphs.size());
  if (remaining >= length) {
    canvas->draw_text_blob(blob, origin.x, origin.y, ui::render::PaintDesc { .color = sung });
    remaining -= length;
    return;
  }

  const auto index = static_cast<std::size_t>(remaining);
  const auto &current = glyphs[index];
  const auto fraction = remaining - std::floor(remaining);
  const auto left = origin.x + current.x / scale;
  const auto right = left + current.w / scale;
  const auto edge = std::lerp(left, right, fraction);
  const auto clip = bounds.make_offset(origin.x, origin.y).make_outset(3.f, 3.f);
  const auto draw_part = [&](const float start, const float end, const Color color) {
    if (end <= start) return;
    canvas->save();
    canvas->clip_rect(Rect::make_ltrb(start, clip.top, end, clip.bottom));
    canvas->draw_text_blob(blob, origin.x, origin.y, ui::render::PaintDesc { .color = color });
    canvas->restore();
  };
  draw_part(clip.left, edge - feather * .5f, sung);
  if (feather > 0.f) {
    // 只在当前字附近做渐变，整句共用同一个字形缓存。
    constexpr int kSteps = 8; // 过渡带分段数
    for (int i = 0; i < kSteps; ++i) {
      const auto x = edge - feather * .5f + i * feather / kSteps;
      draw_part(x, x + feather / kSteps, lerp_premul(sung, pending, (i + .5f) / kSteps));
    }
  }
  draw_part(edge + feather * .5f, clip.right, pending);
  remaining = 0.f;
}
