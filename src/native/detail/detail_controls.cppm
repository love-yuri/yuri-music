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

enum class DetailAction { Mode, Previous, Play, Next, Lyrics };

/** 沉浸页的单色播放按钮。 */
class DetailButton final : public Button {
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

  bool selected = false; // 桌面歌词开启状态

private:
  DetailAction action_; // 按钮用途
};

/** 用频谱作为进度轨道，拖动结束后才修改音频位置。 */
class DetailSlider final : public MouseWidget {
public:
  /**
   * 创建进度条。
   * @param parent 控件区
   */
  explicit DetailSlider(Widget *parent);

  AlbumPalette palette; // 当前专辑的渐变色标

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

/** 底部播放控制区，频谱和进度共用一条贯穿页面的时间轴。 */
export class DetailControls final : public Widget {
public:
  /**
   * 连接播放、切歌及播放模式。
   * @param parent 歌曲详情页
   */
  explicit DetailControls(Widget *parent);

  Signal<> lyrics_clicked; // 切换桌面歌词

  /**
   * 同步桌面歌词的开关状态。
   * @param active 是否已打开
   */
  void set_lyrics_active(bool active) const;

  /**
   * 更新频谱色标。
   * @param palette 当前显示的专辑配色
   */
  void set_palette(const AlbumPalette &palette) const;

  /**
   * 空间不足时将按钮居中，宽屏时为左侧歌曲信息留出空间。
   * @param compact 是否使用窄屏布局
   */
  void set_compact(bool compact);

  /** 返回播放按钮所在区域，供宽屏标题对齐并避让按钮。 */
  [[nodiscard]] Rect button_row() const;

  /** 按照可用空间排列频谱时间轴和播放按钮。 */
  void layout_children() override;

private:
  DetailSlider *progress_;            // 进度
  std::array<DetailButton *, 5> row_; // 传输控制
  bool compact_ = false;              // 按钮居中排列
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

/**
 * 绘制圆角播放三角形，可成对绘制为上一首和下一首。
 * @param canvas 以图标中心为原点的画布
 * @param x 水平偏移
 * @param scale 缩放比例
 * @param color 图形颜色
 */
void draw_triangle(
  Canvas *canvas,
  const float x,
  const float scale,
  const Color color = colors::white
) {
  static const auto shape =
    PathBuilder()
      .move_to(-10.f, -12.f)
      .quad_to(-10.f, -16.f, -6.f, -14.f)
      .line_to(13.f, -2.6f)
      .quad_to(17.f, 0.f, 13.f, 2.6f)
      .line_to(-6.f, 14.f)
      .quad_to(-10.f, 16.f, -10.f, 12.f)
      .close()
      .detach();
  canvas->save();
  canvas->translate(x, 0.f);
  canvas->scale(scale, scale);
  canvas->draw_path(shape, PaintDesc { .color = color });
  canvas->restore();
}

/**
 * 绘制顺序和随机播放标记。
 * @param canvas 图标画布
 * @param random 是否随机播放
 */
void draw_order(Canvas *canvas, const bool random) {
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
  canvas->draw_path(lines.detach(), detail_stroke(0xdfffffff, 2.f));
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
    case DetailAction::Mode: draw_order(canvas, random); break;
    case DetailAction::Previous:
    case DetailAction::Next:
      if (action_ == DetailAction::Previous) canvas->scale(-1.f, 1.f);
      draw_triangle(canvas, -9.f, .62f);
      draw_triangle(canvas, 5.f, .62f);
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
        draw_triangle(canvas, 0.f, 1.f, kInk);
      }
      break;
    }
    case DetailAction::Lyrics: {
      static const auto bubble =
        PathBuilder()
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
      canvas->draw_path(bubble, detail_stroke(0xdfffffff, 1.9f));
      break;
    }
  }
}

DetailSlider::DetailSlider(Widget *parent) : MouseWidget(parent) {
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

DetailControls::DetailControls(Widget *parent) : Widget(parent) {
  progress_ = new DetailSlider(this);
  using enum DetailAction;
  row_ = { new DetailButton(this, Mode),
           new DetailButton(this, Previous),
           new DetailButton(this, Play),
           new DetailButton(this, Next),
           new DetailButton(this, Lyrics) };
  auto &playlist = player::playlist_player();
  auto &audio = player::bass24_player();
  connect(row_[0]->clicked, [this] {
    auto &list = player::playlist_player();
    list.set_random(!list.random());
    request_repaint();
  });
  connect<&player::PlaylistPlayer::previous>(row_[1]->clicked, &playlist);
  connect<&player::AudioPlayer::toggle>(row_[2]->clicked, &audio);
  connect<&player::PlaylistPlayer::next>(row_[3]->clicked, &playlist);
  row_[4]->set_visible(supports_multiple_windows());
  forwarded_signal(row_[4]->clicked, lyrics_clicked);
}

void DetailControls::set_lyrics_active(const bool active) const {
  row_[4]->selected = active;
  request_repaint();
}

void DetailControls::set_palette(const AlbumPalette &palette) const {
  progress_->palette = palette;
}

void DetailControls::set_compact(const bool compact) {
  if (compact_ == compact) return;
  compact_ = compact;
  mark_layout_dirty();
}

Rect DetailControls::button_row() const {
  const auto span = compact_ ? std::min(width(), 356.f) : std::min(width() * .51f, 384.f);
  const auto left = (width() - span) * (compact_ ? .5f : 1.f);
  return Rect::make_xywh(left, height() * .5f, span, height() * .5f);
}

void DetailControls::layout_children() {
  progress_->set_geometry(0, 0, width(), height() * .435f);
  const auto buttons = button_row();
  const auto key = std::min({ 62.f, buttons.width() * .198f, buttons.height() });
  for (std::size_t i = 0; i < row_.size(); ++i) {
    const float size = i == 2 ? key : std::min(43.f, key * .83f);
    const auto inset = std::min(20.f, size * .5f);
    const float x = std::lerp(buttons.left + inset, buttons.right - inset, i * .25f);
    row_[i]->set_geometry(x - size * .5f, buttons.center_y() - size * .5f, size, size);
  }
  Widget::layout_children();
}

} // namespace pages
