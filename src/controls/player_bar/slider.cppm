export module components:player_bar_slider;

import std;
import yuri.core;
import yuri.ui;
import yuri.graphics;
import :player_bar_style;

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
  /**
   * 按住左键拖动时更新音量。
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

  Mode mode_;          // 滑条用途
  float value_ = 0.0f; // 当前值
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
  return mode_ == Mode::Volume ? 8.0f : std::min(4.0f, width() * 0.25f);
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

  constexpr float kRadius = 2.0f;
  const auto track_color = from_argb(vertical ? 50 : 78, 54, 65, 82);
  const float end = std::round(length * value_);
  const auto track = Rect::make_xywh(0.0f, -kRadius, length, 2.0f * kRadius);
  canvas->draw_round_rect(track, kRadius, kRadius, PaintDesc { .color = track_color });
  canvas->draw_round_rect(
    Rect::make_xywh(0.0f, -kRadius, end, 2.0f * kRadius),
    kRadius,
    kRadius,
    PaintDesc { .color = kAccent }
  );
  if (vertical) {
    canvas->draw_circle(end, 0.0f, 7.5f, PaintDesc { .color = colors::white });
    canvas->draw_circle(
      end,
      0.0f,
      7.0f,
      PaintDesc {
        .color = from_argb(42, 24, 31, 42),
        .stroke_width = 1.0f,
        .style = PaintStyle::Stroke,
      }
    );
    canvas->draw_circle(end, 0.0f, 4.5f, PaintDesc { .color = kAccent });
  }
  canvas->restore();
}

void PlayerSlider::update_from_point(const float x, const float y) {
  const bool vertical = mode_ == Mode::Volume;
  const float inset = track_inset();
  const float length = track_length();
  if (length > 0.0f) commit(((vertical ? height() - y : x) - inset) / length);
}

void PlayerSlider::commit(const float value) {
  set_value(value);
  value_changed.emit(value_);
}

bool PlayerSlider::on_mouse_move(const float x, const float y) {
  if (mode_ == Mode::Volume && is_pressed(MouseButton::Left)) update_from_point(x, y);
  return false;
}

bool PlayerSlider::on_mouse_press(const MouseButton button, const float x, const float y) {
  if (button != MouseButton::Left) return false;
  if (mode_ == Mode::Volume) update_from_point(x, y);
  return true;
}

bool PlayerSlider::on_mouse_release(const MouseButton button, const float x, const float y) {
  if (button != MouseButton::Left) return false;
  update_from_point(x, y);
  return true;
}

} // namespace controls::player_bar
