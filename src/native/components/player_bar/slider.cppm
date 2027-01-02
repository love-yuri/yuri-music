export module components:player_bar_slider;

import std;
import yuri.core;
import yuri.ui;
import yuri.graphics;

using namespace yuri;

using namespace graphics;
using ui::Widget;
using ui::MouseButton;
using ui::MouseWidget;
using namespace ui::components;
using ui::render::PaintDesc;

export namespace controls::player_bar {

/** 播放进度与音量共用的滑条控件。 */
class PlayerSlider : public MouseWidget {
public:
  /** 滑条方向及更新方式。 */
  enum class Mode {
    Seek,   // 横向，松开后提交进度
    Volume, // 纵向，拖动和滚轮实时更新音量
  };

  Signal<float> seek_preview;  // 拖动时预览的进度，取消时恢复当前值
  Signal<float> value_changed; // 用户操作后的归一化值

  /**
   * 创建滑条。
   * @param mode 滑条用途
   * @param parent 父控件
   */
  PlayerSlider(Mode mode, Widget *parent);

  /**
   * 同步滑条的当前值，滑块绘制位置变化时请求重绘。
   * @param value 归一化值
   */
  void set_value(float value) noexcept;

  /** 获取滑条当前的归一化值。 */
  [[nodiscard]] float value() const noexcept {
    return value_;
  }

  /**
   * 按步长调整当前值。
   * @param step 有符号的归一化步长
   */
  void adjust(float step);

  /**
   * 在本地区域绘制轨道、填充和音量滑块。
   * @param canvas 目标画布
   */
  void paint(Canvas *canvas) override;

protected:
  bool on_mouse_wheel(float, float delta) override {
    if (mode_ != Mode::Volume || std::abs(delta) <= .001f) return false;
    adjust(std::copysign(.05f, delta));
    return true;
  }

  /**
   * 取消拖动时恢复播放进度。
   * @param button 被取消的按键
   */
  void on_mouse_cancel(MouseButton button) override;

  /**
   * 按住左键拖动时预览播放进度或更新音量。
   * @param x 本地横坐标
   * @param y 本地纵坐标
   * @return 恒为假，移动继续向外层传播
   */
  bool on_mouse_move(float x, float y) override;

  /**
   * 记录左键按下；音量滑条同时立即更新，进度滑条等松开再提交。
   * @param button 按下的按键
   * @param x 本地横坐标
   * @param y 本地纵坐标
   * @return 左键按下时为真，外层控件不再收到这次按下
   */
  bool on_mouse_press(MouseButton button, float x, float y) override;

  /**
   * 松开时提交进度或音量。
   * @param button 松开的按键
   * @param x 本地横坐标
   * @param y 本地纵坐标
   * @return 左键的松开为真，外层控件不再收到这次松开
   */
  bool on_mouse_release(MouseButton button, float x, float y) override;

private:
  /** 获取轨道首尾两端共用的留白。 */
  [[nodiscard]] float track_inset() const noexcept;

  /** 获取扣除首尾留白的实际轨道长度。 */
  [[nodiscard]] float track_length() const noexcept;

  /**
   * 将指针位置换算成滑条值。
   * @param x 本地横坐标
   * @param y 本地纵坐标
   */
  void update_from_point(float x, float y);

  /**
   * 应用用户的操作并发送信号。
   * @param value 归一化值
   */
  void commit(float value);

  /**
   * 按进度切换同一条波浪线的颜色，滑块跟随曲线。
   * @param canvas 原点位于轨道左端的画布
   * @param length 轨道长度
   * @param end 当前进度位置
   */
  void paint_wave(Canvas *canvas, float length, float end);

  CachedPath wave_; // 两段颜色共享同一条路径的描边网格
  float wave_length_ = -1.f;

  Mode mode_;           // 滑条用途
  float preview_ = 0.f; // 拖动时的预览值
  float value_ = 0.0f;  // 当前值
};

PlayerSlider::PlayerSlider(const Mode mode, Widget *parent) : MouseWidget(parent), mode_(mode) {
}

void PlayerSlider::set_value(const float value) noexcept {
  const auto next = std::clamp(value, 0.0f, 1.0f);
  if (next == value_) return;
  // 保留精确进度。绘制时会取整，尚未跨过一个像素的变化无需重画整窗。
  const auto previous = std::exchange(value_, next);
  const auto length = track_length();
  if (length > 0.f && std::round(length * previous) != std::round(length * next)) request_repaint();
}

void PlayerSlider::adjust(const float step) {
  commit(value_ + step);
}

float PlayerSlider::track_inset() const noexcept {
  return mode_ == Mode::Volume ? 8.0f : std::min(6.0f, width() * 0.25f);
}

float PlayerSlider::track_length() const noexcept {
  return (mode_ == Mode::Volume ? height() : width()) - 2.0f * track_inset();
}

void PlayerSlider::paint(Canvas *canvas) {
  const bool vertical = mode_ == Mode::Volume;
  const float inset = track_inset();
  const float length = track_length();
  if (length <= 0.0f) return;

  // 以横向轨道为本地坐标系，音量轨道从底部向上增长。
  canvas->save();
  if (vertical) {
    canvas->translate(width() * 0.5f, height() - inset);
    canvas->rotate(-90.0f);
  } else {
    canvas->translate(inset, height() * 0.5f);
  }

  const float end = std::round(length * (!vertical && is_pressed() ? preview_ : value_));
  if (!vertical) {
    paint_wave(canvas, length, end);
  } else {
    // 音量使用直轨道。
    const auto &palette = ui::theme::theme().colors;
    const auto track = Rect::make_xywh(0.f, -2.5f, length, 5.f);
    canvas->draw_round_rect(track, 2.5f, 2.5f, PaintDesc { .color = palette.track });
    if (end > 0.f) {
      canvas->draw_round_rect(
        Rect::make_xywh(0.f, -2.5f, end, 5.f), 2.5f, 2.5f, PaintDesc { .color = palette.accent }
      );
    }
    canvas->draw_circle(end, 0.f, 7.f, PaintDesc { .color = palette.accent });
  }
  canvas->restore();
}

void PlayerSlider::paint_wave(Canvas *canvas, const float length, const float end) {
  const auto &palette = ui::theme::theme().colors;
  constexpr float kPeriod = 18.f; // 目标波长
  constexpr float kControl = 4.f; // 控制点到轨道中线的距离
  const int count = std::max(1, static_cast<int>(std::round(length / kPeriod)));
  const float period = length / count;
  if (wave_length_ != length) {
    PathBuilder wave;
    wave.move_to(0, 0);
    for (int i = 0; i < count; ++i) {
      const float x = i * period;
      wave.quad_to(x + period * .25f, -kControl, x + period * .5f, 0);
      wave.quad_to(x + period * .75f, kControl, x + period, 0);
    }
    wave_.reset(wave.detach());
    wave_length_ = length;
  }
  const auto segment = [&](const float left, const float right, const Color color) {
    if (right <= left) return;
    canvas->save();
    canvas->clip_rect(Rect::make_xywh(left, -kControl, right - left, 2 * kControl));
    canvas->draw_path(
      wave_, PaintDesc { .color = color, .stroke_width = 2.5f, .style = PaintStyle::Stroke }
    );
    canvas->restore();
  };
  segment(0.f, end, palette.accent);
  segment(end, length, palette.track);

  // 根据同一段二次贝塞尔曲线计算滑块中心。
  const float phase = std::fmod(2.f * end / period, 2.f);
  const float t = phase - std::floor(phase);
  const float y = (phase < 1.f ? -kControl : kControl) * 2.f * t * (1.f - t);
  const float radius = is_pressed() || is_hovered() ? 6.f : 4.f;
  canvas->draw_circle(end, y, radius, PaintDesc { .color = palette.accent });
}

void PlayerSlider::update_from_point(const float x, const float y) {
  const bool vertical = mode_ == Mode::Volume;
  const float inset = track_inset();
  const float length = track_length();
  if (length <= 0.f) return;
  const float ratio = std::clamp(((vertical ? height() - y : x) - inset) / length, 0.f, 1.f);
  if (!vertical && is_pressed(MouseButton::Left)) {
    preview_ = ratio;
    request_repaint();
    seek_preview.emit(preview_);
  } else {
    commit(ratio);
  }
}

void PlayerSlider::commit(const float value) {
  set_value(value);
  value_changed.emit(value_);
}

void PlayerSlider::on_mouse_cancel(const MouseButton button) {
  if (button == MouseButton::Left && mode_ == Mode::Seek) {
    seek_preview.emit(value_);
    request_repaint();
  }
}

bool PlayerSlider::on_mouse_move(const float x, const float y) {
  if (is_pressed(MouseButton::Left)) update_from_point(x, y);
  return false;
}

bool PlayerSlider::on_mouse_press(const MouseButton button, const float x, const float y) {
  if (button != MouseButton::Left) return false;
  update_from_point(x, y);
  return true;
}

bool PlayerSlider::on_mouse_release(const MouseButton button, const float x, const float y) {
  if (button != MouseButton::Left) return false;
  update_from_point(x, y);
  return true;
}

} // namespace controls::player_bar
