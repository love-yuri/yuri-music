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
namespace dsl = ui::dsl;
using controls::player_bar::PlayerSlider;

export namespace components {

/** 挂在窗口上的竖向音量浮层，盖在整棵控件树之上。 */
class VolumeSliderPopup : public MouseWidget {
public:
  /**
   * 创建音量滑条和实时百分比。
   * @param parent DSL 音量浮层的根控件
   */
  explicit VolumeSliderPopup(Widget *parent);

protected:
  /**
   * 在浮层范围内滚动时调节音量。
   * @param delta_x 横向滚动量
   * @param delta_y 纵向滚动量
   * @return 滚动量不为零时为真，这次滚动不再交给浮层之下的控件
   */
  bool on_mouse_wheel(float delta_x, float delta_y) override;

private:
  /**
   * 同步音量和百分比。
   * @param value 归一化音量
   */
  void set_volume(float value) const;

  Label *percent_;       // 音量百分比
  PlayerSlider *slider_; // 竖向音量滑条
};

VolumeSliderPopup::VolumeSliderPopup(Widget *parent) : MouseWidget(parent) {
  auto &audio = player::bass24_player();
  Border *panel = nullptr;
  dsl::VBox()
    .fixed_size(48.f, 142.f)(dsl::Border().ref(panel)(
      dsl::VBox(Alignment::Center)
        .spacing(4.f)(
          dsl::Component<PlayerSlider>(PlayerSlider::Mode::Volume)
            .fixed_size(34.f, 100.f)
            .hcenter()
            .ref(slider_)
            .on<&PlayerSlider::value_changed, &player::AudioPlayer::set_volume>(&audio),
          dsl::Label("").height(18.f).content_align(Alignment::Center).ref(percent_)
        )
    ))
    .mount(this);
  panel->set_border(0x508097b2, 1.f);
  panel->set_style_override([](CardStyle &style, const ui::theme::Theme &theme) {
    style = { .background = theme.colors.surface_solid, .radius = 16.f };
  });
  controls::player_bar::style_caption(*percent_);
  connect<&VolumeSliderPopup::set_volume>(audio.volume_changed);
  set_volume(audio.volume());
}

void VolumeSliderPopup::set_volume(const float value) const {
  slider_->set_value(value);
  percent_->set_text(std::format("{}%", std::lround(value * 100.f)));
}

bool VolumeSliderPopup::on_mouse_wheel(const float, const float delta_y) {
  if (std::abs(delta_y) <= 0.001f) return false;
  slider_->adjust(std::copysign(0.05f, delta_y));
  return true;
}

} // namespace components
