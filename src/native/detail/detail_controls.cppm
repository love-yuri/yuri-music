export module pages:detail_controls;

import std;
import player;
import yuri.core;
import yuri.graphics;
import yuri.ui;
import :capsule_spectrum;
import :album_palette;
import :detail_style;

using namespace yuri;
using namespace graphics;
using namespace ui;
using components::Button;
using render::PaintDesc;

namespace pages {

export enum class DetailAction { Mode, Previous, Play, Next, Lyrics };

/** 沉浸页的单色播放按钮。 */
export class DetailButton final : public Button {
public:
  /**
   * 创建播放按钮。
   * @param parent 控件区
   * @param action 按钮用途
   */
  DetailButton(Widget *parent, DetailAction action);

  /**
   * 按当前播放状态绘制图形。
   * @param canvas 目标画布
   */
  void paint(Canvas *canvas) override;

  void set_selected(bool value) {
    selected = value;
    request_repaint();
  }

private:
  bool selected = false;
  DetailAction action_; // 按钮用途
  CachedPath icon_;     // 仅 DPI、图形或缩放改变时重新细分路径
  bool shuffled_ = false;
};

/** 用频谱作为进度轨道，拖动结束后才修改音频位置。 */
export class DetailSlider final : public MouseWidget {
public:
  /**
   * 创建进度条。
   * @param parent 控件区
   */
  DetailSlider(Widget *parent, const AlbumPalette &palette);

  const AlbumPalette &palette; // 当前专辑的渐变色标

  /**
   * 绘制轨道和拖动预览时间。
   * @param canvas 目标画布
   */
  void paint(Canvas *canvas) override;

  /** 更新时间标签占用的宽度。 */
  void layout_children() override;

protected:
  /**
   * 开始拖动。
   * @param button 鼠标按键
   * @param x 横坐标
   * @param y 纵坐标
   */
  bool on_mouse_press(MouseButton button, float x, float y) override;

  /**
   * 拖动期间预览。
   * @param x 横坐标
   * @param y 纵坐标
   */
  bool on_mouse_move(float x, float y) override;

  /**
   * 提交拖动结果。
   * @param button 鼠标按键
   * @param x 横坐标
   * @param y 纵坐标
   */
  bool on_mouse_release(MouseButton button, float x, float y) override;

private:
  /**
   * 把横坐标转换为播放进度。
   * @param x 指针横坐标
   */
  void preview(float x);

  CapsuleSpectrum spectrum_;     // 播放进度的频谱轨道
  Rect track_;                   // 两端时间标签之间的有效范围
  float ratio_ = 0.f;            // 拖动预览值
  render::RenderText elapsed_;   // 已播放时长
  render::RenderText remaining_; // 剩余时长
  int seconds_ = -1;             // 上次绘制的整秒
  int total_ = -1;               // 上次绘制的总时长
  std::uint64_t request_ = 0;    // 按下时的选曲序号
  std::uint64_t song_ = 0;       // 当前选曲序号
};

/**
 * 创建圆头线条。
 * @param color 前景色
 * @param width 线宽
 */
Paint detail_stroke(const Color color, const float width) {
  Paint stroke = PaintDesc { .color = color, .stroke_width = width, .style = PaintStyle::Stroke };
  stroke.set_stroke_cap(StrokeCap::Round);
  stroke.set_stroke_join(StrokeJoin::Round);
  return stroke;
}

/** 三角形和歌词图标只在构造按钮时生成，播放模式切换时单独更换顺序图标。 */
Path triangle_path() {
  return PathBuilder()
    .move_to(-10.f, -12.f)
    .quad_to(-10.f, -16.f, -6.f, -14.f)
    .line_to(13.f, -2.6f)
    .quad_to(17.f, 0.f, 13.f, 2.6f)
    .line_to(-6.f, 14.f)
    .quad_to(-10.f, 16.f, -10.f, 12.f)
    .close()
    .detach();
}

Path lyrics_path() {
  return PathBuilder()
    .move_to(-6, -8)
    .line_to(6, -8)
    .quad_to(10, -8, 10, -4)
    .line_to(10, 3)
    .quad_to(10, 7, 6, 7)
    .line_to(-2, 7)
    .line_to(-6, 10)
    .line_to(-6, 7)
    .quad_to(-10, 7, -10, 3)
    .line_to(-10, -4)
    .quad_to(-10, -8, -6, -8)
    .close()
    .move_to(-5, -3)
    .line_to(5, -3)
    .move_to(-5, 2)
    .line_to(2, 2)
    .detach();
}

void draw_triangle(
  Canvas *canvas,
  CachedPath &shape,
  const float x,
  const float scale,
  const Color color = colors::white
) {
  canvas->save();
  canvas->translate(x, 0.f);
  canvas->scale(scale, scale);
  canvas->draw_path(shape, PaintDesc { .color = color });
  canvas->restore();
}

Path order_path(const bool random) {
  PathBuilder lines;
  if (random) {
    lines.move_to(-9, -5).cubic_to(0, -5, 0, 5, 9, 5);
    lines.move_to(-9, 5).cubic_to(0, 5, 0, -5, 9, -5);
    for (const float y : { -5.f, 5.f }) {
      lines.move_to(6, y - 3).line_to(9, y).line_to(6, y + 3);
    }
  } else {
    lines.move_to(-9, 4).line_to(-9, -2).quad_to(-9, -6, -5, -6).line_to(5, -6);
    lines.move_to(2, -9).line_to(5, -6).line_to(2, -3);
    lines.move_to(9, -4).line_to(9, 2).quad_to(9, 6, 5, 6).line_to(-5, 6);
    lines.move_to(-2, 3).line_to(-5, 6).line_to(-2, 9);
  }
  return lines.detach();
}

/**
 * 生成时间标签。
 * @param seconds 非负整秒
 */
std::string detail_time(const int seconds) {
  return std::format("{}:{:02}", seconds / 60, seconds % 60);
}

DetailButton::DetailButton(Widget *parent, const DetailAction action) :
  Button("", parent), action_(action) {
  switch (action_) {
    case DetailAction::Mode: icon_.reset(order_path(false)); break;
    case DetailAction::Lyrics: icon_.reset(lyrics_path()); break;
    default: icon_.reset(triangle_path()); break;
  }
  set_min_size(0.f, 0.f);
  set_cursor(CursorShape::Hand);
}

void DetailButton::paint(Canvas *canvas) {
  const auto &audio = player::bass24_player();
  const bool random = player::playlist_player().random();
  canvas->translate(width() * .5f, height() * .5f);
  if (action_ == DetailAction::Play) {
    const auto r = height() * (is_pressed() ? .425f : is_hovered() ? .5f : .466f);
    canvas->draw_circle(0.f, 2.f, r, PaintDesc { .color = 0x30000000 });
    canvas->draw_circle(0.f, 0.f, r, PaintDesc { .color = colors::white });
  } else if (is_hovered() || selected || (action_ == DetailAction::Mode && random)) {
    const float r = std::min(width(), height()) * .46f;
    canvas->draw_circle(0, 0, r, PaintDesc { .color = is_pressed() ? 0x45ffffffu : 0x23ffffffu });
  }
  const auto scale = std::min(1.f, height() / 42.f) * (is_pressed() ? .87f : 1.f);
  canvas->scale(scale, scale);
  switch (action_) {
    case DetailAction::Mode:
      if (random != shuffled_) {
        shuffled_ = random;
        icon_.reset(order_path(random));
      }
      canvas->draw_path(icon_, detail_stroke(0xdfffffff, 2.f));
      break;
    case DetailAction::Previous:
    case DetailAction::Next:
      if (action_ == DetailAction::Previous) canvas->scale(-1.f, 1.f);
      draw_triangle(canvas, icon_, -9.f, .62f);
      draw_triangle(canvas, icon_, 5.f, .62f);
      break;
    case DetailAction::Play: {
      constexpr Color kInk = 0xff191b29;
      const auto factor = std::min(1.f, height() / 55.f) * .78f;
      canvas->scale(factor, factor);
      if (audio.state() == player::PlaybackState::playing) {
        for (const float x : { -11.5f, 2.5f }) {
          canvas->draw_round_rect(
            Rect::make_xywh(x, -14.f, 9.f, 28.f), 2.6f, 2.6f, PaintDesc { .color = kInk }
          );
        }
      } else if (
        audio.state() == player::PlaybackState::loading
        || audio.state() == player::PlaybackState::fetching
      ) {
        canvas->rotate(static_cast<float>(profiling::frame_clock.now % 1000000) * .00036f);
        for (int i = 0; i < 10; ++i) {
          canvas->draw_circle(
            0.f, -12.f, 2.f, PaintDesc { .color = with_alpha_f(kInk, .1f * (i + 1)) }
          );
          canvas->rotate(36.f);
        }
        if (attached_window()) attached_window()->request_animation_frame();
      } else {
        draw_triangle(canvas, icon_, 0.f, 1.f, kInk);
      }
      break;
    }
    case DetailAction::Lyrics: {
      canvas->draw_path(icon_, detail_stroke(0xdfffffff, 1.9f));
      break;
    }
  }
}

DetailSlider::DetailSlider(Widget *parent, const AlbumPalette &colors) :
  MouseWidget(parent), palette(colors) {
  set_cursor(CursorShape::Hand);
  for (auto *label : { &elapsed_, &remaining_ }) {
    label->set_font(detail_font(13.f, true, "0:00"));
    label->set_color(0xcfffffff);
  }
  elapsed_.set_alignment(layout::Alignment::CenterLeft);
  remaining_.set_alignment(layout::Alignment::CenterRight);
  connect(player::bass24_player().song_changed, [this](const auto &) {
    ++song_;
    spectrum_.reset();
  });
  connect(player::bass24_player().seeked, [this] {
    spectrum_.reset();
    request_repaint();
  });
}

void DetailSlider::layout_children() {
  elapsed_.update(local_bounds());
  remaining_.update(local_bounds());
  // 播放到首尾时，星轨和两端的时间标签之间仍要留出空隙。
  const auto inset = std::min(width() * .22f, width() < 450.f ? 53.f : 58.f);
  const auto h = std::max(0.f, height() - 14.f);
  track_ = Rect::make_xywh(inset, 7.f, width() - 2.f * inset, h);
}

void DetailSlider::paint(Canvas *canvas) {
  const auto &audio = player::bass24_player();
  const bool dragging = is_pressed() && request_ == song_;
  const double duration = audio.state() == player::PlaybackState::fetching ? 0.0 : audio.duration();
  const auto ratio =
    dragging       ? ratio_ :
    duration > 0.0 ? std::clamp(static_cast<float>(audio.position() / duration), 0.f, 1.f) :
                     0.f;
  const float emphasis = dragging ? 1.f : is_hovered() ? .55f : 0.f;
  if (spectrum_.draw(canvas, track_, palette, ratio, emphasis) && attached_window()) {
    attached_window()->request_animation_frame();
  }
  const auto total = static_cast<int>(std::round(duration));
  const auto seconds = std::min(total, static_cast<int>(ratio * duration));
  if (seconds != seconds_ || total != total_) {
    seconds_ = seconds;
    total_ = total;
    elapsed_.set_text(detail_time(seconds));
    remaining_.set_text("-" + detail_time(total - seconds));
  }
  elapsed_.draw(canvas);
  remaining_.draw(canvas);
}

void DetailSlider::preview(const float x) {
  ratio_ = std::clamp((x - track_.left) / std::max(1.f, track_.width()), 0.f, 1.f);
  request_repaint();
}

bool DetailSlider::on_mouse_press(const MouseButton button, const float x, const float) {
  if (button != MouseButton::Left) return false;
  grab_mouse();
  request_ = song_;
  preview(x);
  return true;
}

bool DetailSlider::on_mouse_move(const float x, const float) {
  if (is_pressed() && request_ == song_) preview(x);
  return true;
}

bool DetailSlider::on_mouse_release(const MouseButton button, const float x, const float) {
  if (button != MouseButton::Left) return false;
  release_mouse();
  if (request_ != song_) return false;
  preview(x);
  auto &audio = player::bass24_player();
  audio.seek(audio.duration() * ratio_);
  return true;
}

} // namespace pages
