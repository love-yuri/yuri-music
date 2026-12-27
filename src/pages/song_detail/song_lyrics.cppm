export module pages:song_lyrics;

import std;
import lyric_layout;
import player;
import qq_music_api;
import yuri.core;
import yuri.graphics;
import yuri.ui;
import :detail_style;

using namespace yuri;
using namespace graphics;
using namespace ui;
using qqmusic_api::song::LrcLine;

namespace pages {

/** 歌曲详情里的歌词列。只排版进入视口的歌词，按实际播放位置定位。 */
export class SongLyrics final : public MouseWidget, public runtime::AsyncLifetime {
public:
  /**
   * 绑定播放进度跳转。
   * @param parent 所属详情页
   */
  explicit SongLyrics(Widget *parent);

  /**
   * 按歌曲标识加载歌词，再次展开相同歌曲时复用已加载的歌词。
   * @param mid 歌曲标识
   */
  void show_song(const std::string &mid);

  /** 可用行宽变化后清除换行缓存。 */
  void layout_children() override;

  /**
   * 围绕当前句向上下两侧绘制可见歌词。
   * @param canvas 目标画布
   */
  void paint(Canvas *canvas) override;

protected:
  /**
   * 更新可跳转的歌词提示。
   * @param x 指针横坐标
   * @param y 指针纵坐标
   */
  bool on_mouse_move(float x, float y) override;

  /**
   * 取消悬停提示。
   * @param x 指针横坐标
   * @param y 指针纵坐标
   */
  void on_mouse_leave(float x, float y) override;

  /**
   * 记录按下时命中的歌词。
   * @param button 鼠标按键
   * @param x 指针横坐标
   * @param y 指针纵坐标
   */
  bool on_mouse_press(MouseButton button, float x, float y) override;

  /**
   * 在同一句上松开时跳转。
   * @param button 鼠标按键
   * @param x 指针横坐标
   * @param y 指针纵坐标
   */
  bool on_mouse_release(MouseButton button, float x, float y) override;

private:
  struct Line {
    std::int64_t start; // 开始时间（毫秒）
    std::int64_t end;   // 结束时间，末句为零时使用音频时长
    std::string text;   // 歌词正文
    LyricLayout layout; // 按当前列宽折行后的字形
    float width = 0.f;  // 最宽一行的墨迹宽度
    float height = 0.f; // 聚焦时的总高度
  };

  struct Hit {
    Rect bounds; // 本帧显示区域
    int index;   // 对应的歌词下标
  };

  /**
   * 获取并解析 LRC，忽略切歌前发出的请求。
   * @param mid 请求时的歌曲标识
   */
  runtime::DetachedTask load_lyrics(std::string mid);

  /**
   * 合并相同时间戳并保留空标签指定的收尾时间。
   * @param lyrics 按时间排序的歌词
   */
  void set_lines(std::vector<LrcLine> lyrics);

  /**
   * 按需排版并返回整句所需高度。
   * @param index 歌词下标
   */
  float line_height_at(int index);

  /**
   * 绘制一整句和悬停提示。
   * @param canvas 目标画布
   * @param index 歌词下标
   * @param center 整句中心纵坐标
   * @param focus 聚焦进度，换行回弹时短暂超过 1
   * @param progress 当前句已唱比例
   */
  void draw_line(Canvas *canvas, int index, float center, float focus, float progress);

  /**
   * 找出指针下方的可播放歌词。
   * @param x 指针横坐标
   * @param y 指针纵坐标
   */
  [[nodiscard]] int line_at(float x, float y) const;

  std::string mid_;           // 当前歌词所属歌曲
  bool loading_ = false;      // 正在等待当前歌曲的歌词
  std::uint64_t request_ = 0; // 快速切回同一首歌时只接收最新的结果
  std::vector<Line> lines_;   // 按时间排序的非空歌词
  std::vector<Hit> hits_;     // 上一帧的可点击区域
  render::RenderText status_; // 加载或无歌词提示
  float size_ = 0.f;          // 当前句字号
  float line_width_ = 0.f;    // 最近一次排版时的可用宽度
  std::int64_t seek_ms_ = -1; // 最近一次手动定位，跳转之前的过渡视为已结束
  int pressed_ = -1;          // 按下时命中的歌词
  Point pointer_ {};          // 鼠标停留的位置
};

constexpr float kRestScale = .85f;   // 非当前行缩小比例
constexpr float kGutter = 16.f;      // 两侧预留的悬停图标宽度
constexpr float kPeakScale = 1.045f; // 当前句回弹时的最大缩放比例

/**
 * 在给定时间段内平滑交接，首尾速度均为零。
 * @param elapsed 距离时间戳的毫秒数，可为负数
 * @param start 过渡起点
 * @param end 过渡终点
 */
float ease_line(const float elapsed, const float start, const float end) {
  const auto t = std::clamp((elapsed - start) / (end - start), 0.f, 1.f);
  return t * t * (3.f - 2.f * t);
}

/**
 * 位移接近终点时短暂回弹，密集歌词的回弹在下一次移动中自然消退。
 * @param elapsed 距离时间戳的毫秒数
 */
float rebound(const float elapsed) {
  return ease_line(elapsed, 140.f, 310.f) * (1.f - ease_line(elapsed, 310.f, 540.f));
}

/**
 * 让聚焦句在最高点略微放大，墨迹始终落在预留的宽度内。
 * @param focus 聚焦进度
 */
float line_scale(const float focus) {
  return std::min(
    kPeakScale, std::lerp(kRestScale, 1.f, focus) + .24f * std::max(0.f, focus - 1.f)
  );
}

SongLyrics::SongLyrics(Widget *parent) : MouseWidget(parent) {
  status_.set_alignment(layout::Alignment::Center);
  status_.set_font(detail_font(22.f, true, "歌词"));
  status_.set_color(0xafffffff);
  connect(player::bass24_player().seeked, [this] {
    // 拖动进度条时直接定位，不滚动经过整段歌词。
    seek_ms_ = static_cast<std::int64_t>(player::bass24_player().position() * 1000.0);
    request_repaint();
  });
}

void SongLyrics::show_song(const std::string &mid) {
  seek_ms_ = -1;
  pressed_ = -1;
  hits_.clear();
  if (mid == mid_ && (loading_ || !lines_.empty())) return;
  lines_.clear();
  mid_ = mid;
  ++request_;
  status_.set_text(mid.empty() ? "暂无歌词" : "正在加载歌词…");
  loading_ = !mid.empty();
  if (loading_) load_lyrics(mid);
}

runtime::DetachedTask SongLyrics::load_lyrics(const std::string mid) {
  const auto request = request_;
  std::vector<LrcLine> lyrics;
  try {
    const auto text = co_await qqmusic_api::song::get_song_lyrics(mid);
    lyrics = qqmusic_api::song::parse_lrc(text);
  } catch (const std::exception &error) {
    yuri::warn("加载歌词失败: {}", error.what());
  }
  co_await runtime::ui_thread();
  if (request != request_) co_return;
  loading_ = false;
  set_lines(std::move(lyrics));
}

void SongLyrics::set_lines(std::vector<LrcLine> lyrics) {
  lines_.clear();
  for (auto &entry : lyrics) {
    if (!lines_.empty()) {
      auto &last = lines_.back();
      if (entry.time_ms == last.start) {
        if (!entry.text.empty()) last.text = std::move(entry.text);
        continue;
      }
      if (!last.end) last.end = entry.time_ms;
    }
    if (!entry.text.empty()) {
      lines_.push_back({ entry.time_ms, 0, std::move(entry.text) });
    }
  }
  if (lines_.empty()) status_.set_text("暂无歌词");
  pressed_ = -1;
  hits_.clear();
  request_repaint();
}

void SongLyrics::layout_children() {
  const auto available = std::max(1.f, (width() - 2.f * kGutter) / kPeakScale);
  const auto size =
    std::clamp(std::round(std::min(available / 14.5f, height() / 9.5f)), 20.f, 43.f);
  if (line_width_ != available || size_ != size) {
    line_width_ = available;
    size_ = size;
    for (auto &line : lines_) line.height = 0.f;
  }
  status_.update(local_bounds());
}

float SongLyrics::line_height_at(const int index) {
  auto &line = lines_[index];
  if (line.height == 0.f) {
    line.width =
      line.layout.typeset(line.text, size_, line_width_, detail_font(size_, true, line.text)).width;
    line.layout.row_height = size_ * 1.24f;
    line.height = line.layout.row_height * static_cast<float>(line.layout.rows.size());
  }
  return line.height;
}

void SongLyrics::paint(Canvas *canvas) {
  hits_.clear();
  canvas->clip_rect(local_bounds());
  if (lines_.empty()) {
    status_.draw(canvas);
    return;
  }

  const auto &audio = player::bass24_player();
  const auto ms = static_cast<std::int64_t>(audio.position() * 1000.0);
  const auto next = std::ranges::upper_bound(lines_, ms, {}, &Line::start);
  const int active = static_cast<int>(next - lines_.begin()) - 1;
  const int anchor = std::max(0, active);
  const auto count = static_cast<int>(lines_.size());
  const auto gap = size_ * .86f;
  const auto duration = static_cast<std::int64_t>(audio.duration() * 1000.0);
  const auto progress = [&](const int i) {
    const auto &line = lines_[i];
    const auto end = line.end ? line.end : duration;
    if (end <= line.start) return 0.f;
    return std::clamp(static_cast<float>(ms - line.start) / (end - line.start), 0.f, 1.f);
  };
  const auto age = [&](const int i) {
    if (i >= count) return -1000.f;
    const auto start = lines_[i].start;
    if (start <= seek_ms_ && ms >= start) return 1000.f;
    return static_cast<float>(ms - start);
  };
  // 用相邻两个时间戳的淡入之差分配聚焦权重，交界处两句同时参与。
  const auto focus = [&](const int i) {
    const auto enter = ease_line(age(i), -130.f, 185.f);
    const auto exit = ease_line(age(i + 1), -130.f, 185.f);
    return (enter - exit) * (1.f + .11f * rebound(age(i)));
  };
  const auto half_height = [&](const int i) {
    return .5f * line_height_at(i) * line_scale(focus(i));
  };
  const auto position = [&](const int i) {
    const auto h = line_height_at(i);
    const auto overflow = std::max(0.f, h + gap - height());
    return height() * .49f + overflow * (.5f - progress(i));
  };

  // 只处理视口附近正在交接的时间戳。即使上一段没走完，下一段也能接着滚动。
  const auto first = std::max(
    1,
    static_cast<int>(std::ranges::lower_bound(lines_, ms - 680, {}, &Line::start) - lines_.begin())
  );
  const auto last =
    static_cast<int>(std::ranges::upper_bound(lines_, ms + 220, {}, &Line::start) - lines_.begin());
  const auto offset = [&](const int i) {
    float delta = 0.f;
    for (int k = first; k < last; ++k) {
      const auto delay = std::clamp(i - k, -2, 4) * 24.f;
      const auto t = age(k) - delay;
      const auto move = ease_line(t, -160.f, 255.f);
      const auto distance =
        half_height(k - 1) + gap + half_height(k) + position(k - 1) - position(k);
      // 锚点越过时间戳时补回整段距离，前后两帧的绝对坐标保持连续。
      delta += ((k <= active ? 1.f : 0.f) - move) * distance;
      const auto spacing = lines_[k].start - lines_[k - 1].start;
      const auto strength = std::clamp(spacing / 650.f, .2f, 1.f);
      delta -= std::min(distance, size_ * 2.5f) * .095f * strength * rebound(t);
    }
    return delta;
  };
  const auto center = position(anchor);
  const auto half = half_height(anchor);
  const auto &line = lines_[anchor];
  if (active < 0 && line.start > 800) {
    // 前奏的三个圆点按播放时间依次亮起，在第一句开始前淡出。
    const auto t = static_cast<float>(ms) / line.start;
    const auto fade = std::min(1.f, (1.f - t) * 6.f);
    const auto y = center - half - gap;
    if (y > size_ * .2f) {
      for (int i = 0; i < 3; ++i) {
        const auto lit = std::clamp(3.f * t - i, 0.f, 1.f);
        const auto color = with_alpha_f(colors::white, fade * (.35f + lit * .65f));
        canvas->draw_circle(
          width() * .5f + (i - 1) * .46f * size_,
          y,
          size_ * (.11f + .035f * lit),
          render::PaintDesc { .color = color }
        );
      }
    }
  }
  draw_line(canvas, anchor, center + offset(anchor), focus(anchor), progress(anchor));
  for (const int direction : { -1, 1 }) {
    auto edge = center + direction * (half + gap);
    for (int i = anchor + direction; i >= 0 && i < count; i += direction) {
      const auto y = edge + offset(i);
      if (direction < 0 ? y <= 0.f : y >= height()) break;
      const auto radius = half_height(i);
      draw_line(canvas, i, y + direction * radius, focus(i), progress(i));
      edge += direction * (2.f * radius + gap);
    }
  }
}

void SongLyrics::draw_line(
  Canvas *canvas,
  const int index,
  const float center,
  const float focus,
  const float progress
) {
  auto &line = lines_[index];
  const auto scale = line_scale(focus);
  const auto highlight = std::min(1.f, focus);
  const auto top = center - line.height * scale * .5f;
  // 仅露出少量笔画时不响应点击。
  const auto inset = size_ * .6f;
  const auto bottom = top + line.height * scale;
  if (bottom <= inset || top >= height() - inset) return;
  const auto bounds = Rect::make_ltrb(0.f, top - 5.f, width(), bottom + 5.f);
  hits_.push_back({ bounds, index });
  const bool hover = is_hovered() && line_at(pointer_.x, pointer_.y) == index;
  if (hover) {
    static const auto triangle =
      PathBuilder().move_to(1.f, -5.f).line_to(9.f, 0.f).line_to(1.f, 5.f).close().detach();
    canvas->save();
    canvas->translate((width() - line.width * scale) * .5f - kGutter, center);
    canvas->draw_path(triangle, render::PaintDesc { .color = 0xe6ffffff });
    canvas->restore();
  }

  // 按离演唱位置的距离逐渐失焦。只模糊歌词本身，当前句和指针下的句子保持清晰。
  const auto distance = std::abs(center - height() * .49f) / size_;
  const auto sigma = hover ? 0.f : (1.f - highlight) * std::min(2.3f, distance * .315f);
  const auto blur = sigma >= .28f;
  if (blur) {
    Paint layer;
    layer.set_blur_sigma(sigma);
    const auto area = Rect::make_ltrb(
      0.f,
      std::max(0.f, bounds.top - sigma * 3.f),
      width(),
      std::min(height(), bounds.bottom + sigma * 3.f)
    );
    canvas->save_layer(&area, &layer);
  }
  canvas->save();
  canvas->translate(width() * .5f, top);
  canvas->scale(scale, scale);
  auto remaining = focus > 0.f ? progress * static_cast<float>(line.layout.count) : 0.f;
  auto y = line.layout.row_height * .5f;
  const auto &matrix = canvas->total_matrix();
  for (auto &row : line.layout.rows) {
    const auto cy = top + y * scale;
    const auto edge = std::min(cy, height() - cy);
    const auto fade = std::clamp((edge - size_ * .24f) / std::max(1.f, height() * .19f), 0.f, 1.f);
    const auto alpha = hover ? .94f : .46f;
    const auto pending = std::lerp(alpha, hover ? .82f : .66f, highlight);
    const auto sung = std::lerp(alpha, 1.f, highlight);
    // 每个视觉行以自身墨迹中心对齐，缩放、折行和进度推进均不改变横向中心。
    const auto x = std::round(matrix.trans_x - row.bounds.center_x() * matrix.scale_x);
    row.origin = Point::make((x - matrix.trans_x) / matrix.scale_x, y - row.bounds.center_y());
    row.draw(
      canvas,
      remaining,
      with_alpha_f(colors::white, pending * fade),
      with_alpha_f(colors::white, sung * fade),
      size_ * .9f
    );
    y += line.layout.row_height;
  }
  canvas->restore();
  if (blur) canvas->restore();
}

int SongLyrics::line_at(const float x, const float y) const {
  const auto state = player::bass24_player().state();
  if (state != player::PlaybackState::playing && state != player::PlaybackState::paused) return -1;
  if (!local_bounds().contains(x, y)) return -1;
  for (const auto &hit : hits_) {
    if (hit.bounds.contains(x, y)) return hit.index;
  }
  return -1;
}

bool SongLyrics::on_mouse_move(const float x, const float y) {
  pointer_ = Point::make(x, y);
  set_cursor(line_at(x, y) >= 0 ? CursorShape::Hand : CursorShape::Arrow);
  request_repaint();
  return true;
}

void SongLyrics::on_mouse_leave(const float, const float) {
  set_cursor(std::nullopt);
  request_repaint();
}

bool SongLyrics::on_mouse_press(const MouseButton button, const float x, const float y) {
  if (button != MouseButton::Left) return false;
  pressed_ = line_at(x, y);
  return true;
}

bool SongLyrics::on_mouse_release(const MouseButton button, const float x, const float y) {
  if (button != MouseButton::Left) return false;
  const auto index = std::exchange(pressed_, -1);
  if (index >= 0 && index == line_at(x, y)) {
    player::bass24_player().seek(std::max(0.0, lines_[index].start / 1000.0));
  }
  return true;
}

} // namespace pages
