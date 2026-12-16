export module lyrics_window:text;

import std;
import yuri.graphics;
import yuri.ui;

using namespace yuri;
using namespace graphics;
using namespace ui;

constexpr Color kPending = 0xfff8faff; // 未唱部分和歌曲信息
constexpr Color kSung = 0xffff799b;    // 已唱部分沿用播放栏的玫红色系
constexpr Color kOutline = 0xff101520; // 在亮色桌面上隔开字形和背景

/** 桌面歌词正文。换行或改字号时排版，播放时只移动填色的裁剪边界。 */
export class LyricsText final : public Widget {
public:
  using Widget::Widget;

  /**
   * 排版整句歌词，返回正文所需尺寸。
   * @param text 当前歌词或歌曲信息
   * @param size 歌词字号
   * @param max_width 扣除两侧按钮后的可用宽度
   */
  Size typeset(std::string_view text, float size, float max_width);

  /**
   * 按当前行的时间进度同步填色。
   * @param progress 已唱比例，歌曲信息传入零
   */
  void set_progress(float progress);

  /**
   * 判断指针是否落在字形笔画上。
   * @param x 正文内横坐标
   * @param y 正文内纵坐标
   */
  [[nodiscard]] bool hits_ink(float x, float y) const;

  /**
   * 收集每个字形的墨迹矩形，坐标相对正文左上角；尚未绘制时没有字形坐标，不产生矩形。
   * @param rects 接收矩形
   */
  void collect_ink_bounds(std::vector<Rect> &rects) const;

  /** 获取描边宽度，随行高变化。 */
  [[nodiscard]] float outline_width() const noexcept {
    return std::clamp(line_height_ * 0.075f, 2.5f, 5.f);
  }

  /**
   * 居中绘制描边、底色和逐字填色。
   * @param canvas 目标画布
   */
  void paint(Canvas *canvas) override;

private:
  struct Row {
    TextBlobPtr blob; // 包含当前视觉行的全部字形
    Rect bounds;      // 相对基线的墨迹边界
    Point origin;     // 与画布像素对齐的基线原点
  };

  std::vector<Row> rows_; // 同一句歌词折成的各行
  float line_height_ = 0; // 当前行高
  float scale_ = 0;       // 上一次绘制的像素密度
  float progress_ = 0;    // 当前歌词的已唱比例
  std::size_t count_ = 0; // 可见字形总数，空格不占用演唱时间
};

/**
 * 从字形图集读取笔画覆盖率，排除空格、字间距和字形内部留白。
 * @param glyph 画布实际使用的字形
 * @param x 相对基线原点的物理横坐标
 * @param y 相对基线原点的物理纵坐标
 */
bool covers_pixel(const PositionedGlyph &glyph, const float x, const float y) {
  const auto dx = x - glyph.x;
  const auto dy = y - glyph.y;
  if (dx < 0 || dx >= glyph.w || dy < 0 || dy >= glyph.h) return false;

  const auto &atlas = global_glyph_atlas();
  const auto column = static_cast<std::size_t>(glyph.u0 * atlas.width() + dx);
  const auto row = static_cast<std::size_t>(glyph.v0 * atlas.height() + dy);
  return atlas.pixels()[row * atlas.width() + column] != 0;
}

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

Size LyricsText::typeset(const std::string_view text, const float size, const float max_width) {
  auto font = font::bold_font();
  font.set_size(size);
  font.set_hinting(false);
  font.set_subpixel(true);
  line_height_ = line_height(font);
  rows_.clear();
  count_ = 0;
  scale_ = 0;
  float width = 0;
  const auto append = [&](const std::string_view part) {
    auto blob = TextBlob::make(part, font);
    if (!blob) return;
    const auto bounds = text_bounds(font, part);
    width = std::max(width, bounds.width());
    count_ += blob->glyphs().size();
    rows_.push_back({ std::move(blob), bounds, {} });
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
  request_repaint();
  return Size::make(width, line_height_ * static_cast<float>(rows_.size()));
}

void LyricsText::set_progress(const float progress) {
  if (progress_ == progress) return;
  progress_ = progress;
  request_repaint();
}

bool LyricsText::hits_ink(const float x, const float y) const {
  if (scale_ <= 0) return false;
  for (const auto &row : rows_) {
    row.blob->ensure_fresh();
    for (const auto &glyph : row.blob->glyphs(0, scale_)) {
      if (covers_pixel(glyph, (x - row.origin.x) * scale_, (y - row.origin.y) * scale_)) {
        return true;
      }
    }
  }
  return false;
}

void LyricsText::collect_ink_bounds(std::vector<Rect> &rects) const {
  if (scale_ <= 0) return;
  for (const auto &row : rows_) {
    row.blob->ensure_fresh();
    for (const auto &glyph : row.blob->glyphs(0, scale_)) {
      if (glyph.w <= 0.f || glyph.h <= 0.f) continue;
      const auto x = row.origin.x + glyph.x / scale_;
      const auto y = row.origin.y + glyph.y / scale_;
      rects.push_back(Rect::make_xywh(x, y, glyph.w / scale_, glyph.h / scale_));
    }
  }
}

void LyricsText::paint(Canvas *canvas) {
  const auto &matrix = canvas->total_matrix();
  scale_ = matrix.scale_x;
  const auto stroke = render::PaintDesc {
    .color = kOutline,
    .stroke_width = outline_width(),
    .style = PaintStyle::Stroke,
  };
  auto remaining = progress_ * static_cast<float>(count_);
  auto center_y = (height() - line_height_ * (static_cast<float>(rows_.size()) - 1.f)) * 0.5f;
  for (auto &row : rows_) {
    // 基线原点吸附到整像素，使绘制和命中检测共用同一份字形位图。
    const auto x = (width() - row.bounds.width()) * 0.5f - row.bounds.left;
    const auto y = center_y - (row.bounds.top + row.bounds.bottom) * 0.5f;
    const auto ox = (std::round(x * scale_ + matrix.trans_x) - matrix.trans_x) / scale_;
    const auto oy = (std::round(y * scale_ + matrix.trans_y) - matrix.trans_y) / scale_;
    row.origin = Point::make(ox, oy);
    center_y += line_height_;
    canvas->draw_text_blob(row.blob, ox, oy, stroke);
    const auto &glyphs = row.blob->glyphs(0, scale_);
    const auto count = static_cast<float>(glyphs.size());
    const auto fill = remaining >= count ? kSung : kPending;
    canvas->draw_text_blob(row.blob, ox, oy, render::PaintDesc { .color = fill });
    if (remaining > 0 && remaining < count) {
      // 每个可见字形占一个时间段，段内按该字的实际墨迹宽度推进。
      const auto &current = glyphs[static_cast<std::size_t>(remaining)];
      const auto fraction = remaining - std::floor(remaining);
      const auto edge = ox + (current.x + current.w * fraction) / scale_;
      canvas->save();
      canvas->clip_rect(Rect::make_xywh(0, 0, edge, height()));
      canvas->draw_text_blob(row.blob, ox, oy, render::PaintDesc { .color = kSung });
      canvas->restore();
    }
    remaining -= count;
  }
}
