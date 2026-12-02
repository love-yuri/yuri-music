export module pages:profile_qr;

import yuri.ui;
import :profile_style;

using namespace ui::layout;
using namespace ui::widgets;
using namespace pages::profile_style;

export namespace pages {

/** 提供二维码占位区、提示文字和操作按钮。 */
class ProfileQr final : public Widget {
public:
  /**
   * 创建扫码面板。
   * @param parent 父控件
   */
  explicit ProfileQr(Widget *parent);

  /** 获取返回资料卡的按钮。 */
  [[nodiscard]] Button &back_button() const;

private:
  Button *back_; // 返回资料卡
};

} // namespace pages

pages::ProfileQr::ProfileQr(Widget *parent) : Widget(parent) {
  auto *const column = new VBoxLayout(VerticalAlignment::Top);
  column->set_spacing(16.0f);
  set_layout(column);

  make_label(this, "QQ 音乐扫码登录", 22.0f, kTitle, Alignment::Center);
  auto *const frame = new Border(this);
  frame->set_background(0xffffffff);
  frame->set_radius(14.0f);
  frame->set_padding(12.0f);
  frame->set_fixed_size(184.0f, 184.0f);
  frame->set_horizontal_alignment(HorizontalAlignment::Center);
  make_label(frame, "二维码", 14.0f, kMuted, Alignment::Center);
  make_label(this, "请使用手机 QQ 扫一扫", 14.0f, kMuted, Alignment::Center);

  auto *const actions = new Widget(this);
  auto *const row = new HBoxLayout();
  row->set_spacing(10.0f);
  actions->set_layout(row);

  back_ = new Button("返回", actions);
  back_->set_style(button_styles(false));
  back_->set_fixed_height(40.0f);
  back_->set_min_width(0.0f);

  auto *const refresh = new Button("刷新二维码", actions);
  refresh->set_style(button_styles(true));
  refresh->set_fixed_height(40.0f);
  refresh->set_min_width(0.0f);
}

Button &pages::ProfileQr::back_button() const {
  return *back_;
}
