export module components:player_bar_volume_popup;

import std;
import player;
import yuri.graphics;
import yuri.ui;
import :player_bar_slider;
import :player_bar_style;

using namespace yuri;

using namespace graphics;
using namespace ui::layout;
using namespace ui::components;

using ui::Widget;
using ui::MouseWidget;
using ui::render::PaintDesc;
using controls::player_bar::PlayerSlider;

export namespace components {

/** 挂在窗口上的竖向音量浮层，盖在整棵控件树之上。 */
class VolumeSliderPopup : public MouseWidget {
public:
  static constexpr float kPreferredWidth = 52.0f;   // 浮层宽度
  static constexpr float kPreferredHeight = 142.0f; // 浮层高度

  /**
   * 创建音量浮层及滑条。浮层由窗口持有，用 WindowBase::add_overlay 挂到窗口上。
   */
  VolumeSliderPopup();

  /**
   * 绘制浮层面板和扬声器状态。
   * @param canvas 目标画布
   */
  void paint(Canvas *canvas) override;

protected:
  /**
   * 在浮层范围内滚动时调节音量。
   * @param delta_x 横向滚动量
   * @param delta_y 纵向滚动量
   * @return 滚动量不为零时为真，这次滚动不再交给浮层之下的控件
   */
  bool on_mouse_wheel(float delta_x, float delta_y) override;

private:
  PlayerSlider *slider_; // 竖向音量滑条
};

VolumeSliderPopup::VolumeSliderPopup() :
  MouseWidget(nullptr), slider_(new PlayerSlider(PlayerSlider::Mode::Volume, this)) {
  set_fixed_size(kPreferredWidth, kPreferredHeight);
  set_visible(false);
  set_layout(new VBoxLayout);
  slider_->set_fixed_size(30.0f, 100.0f);
  slider_->set_horizontal_alignment(HorizontalAlignment::Center);
  slider_->set_margin(Insets::from_top(12.0f));
  auto &audio = player::bass24_player();
  slider_->set_value(audio.volume());
  connect<&player::AudioPlayer::set_volume>(slider_->value_changed, &audio);
  connect<&PlayerSlider::set_value>(audio.volume_changed, slider_);
}

void VolumeSliderPopup::paint(Canvas *canvas) {
  constexpr float kRadius = 18.0f;
  const auto panel = local_bounds().make_inset(4.0f, 4.0f);
  using namespace controls::player_bar;
  draw_shadow(
    canvas,
    panel.make_offset(0.0f, 5.0f).make_inset(3.0f, 3.0f),
    kRadius,
    10.0f,
    from_argb(34, 24, 31, 42)
  );
  canvas->draw_round_rect(
    panel, kRadius, kRadius, PaintDesc { .color = from_argb(242, 255, 255, 255) }
  );
  canvas->draw_round_rect(
    panel.make_inset(0.5f, 0.5f),
    kRadius - 0.5f,
    kRadius - 0.5f,
    PaintDesc {
      .color = from_argb(136, 255, 255, 255),
      .stroke_width = 1.0f,
      .style = PaintStyle::Stroke,
    }
  );
  draw_speaker(
    canvas,
    Point::make(width() * 0.5f, height() - 21.0f),
    slider_->value() <= 0.001f,
    kTextSecondary
  );
}

bool VolumeSliderPopup::on_mouse_wheel(const float, const float delta_y) {
  if (std::abs(delta_y) <= 0.001f) return false;
  slider_->adjust(std::copysign(0.05f, delta_y));
  return true;
}

} // namespace components
