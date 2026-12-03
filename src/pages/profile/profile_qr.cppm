export module pages:profile_qr;

import yuri.ui;

using namespace ui::layout;
using namespace ui::widgets;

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
  const auto &colors = ui::theme::theme().colors; // 主题颜色令牌
  auto *const column = new VBoxLayout(VerticalAlignment::Top);
  column->set_spacing(16.0f);
  set_layout(column);

  auto *const title = new Label("QQ 音乐扫码登录", this);
  title->set_role(LabelRole::Title);
  title->set_context_alignment(Alignment::Center);

  auto *const frame = new Border(this);
  frame->set_background(colors.surface_solid);
  frame->set_radius(14.0f);
  frame->set_padding(12.0f);
  frame->set_fixed_size(184.0f, 184.0f);
  frame->set_horizontal_alignment(HorizontalAlignment::Center);
  auto *const placeholder = new Label("二维码", frame);
  placeholder->set_style({ .font_size = 14.0f, .color = colors.text_muted });
  placeholder->set_context_alignment(Alignment::Center);
  auto *const hint = new Label("请使用手机 QQ 扫一扫", this);
  hint->set_style({ .font_size = 14.0f, .color = colors.text_muted });
  hint->set_context_alignment(Alignment::Center);

  auto *const actions = new Widget(this);
  auto *const row = new HBoxLayout();
  row->set_spacing(10.0f);
  actions->set_layout(row);

  back_ = new Button("返回", actions);
  back_->set_variant(ButtonVariant::Default);
  back_->set_fixed_height(40.0f);
  back_->set_min_width(0.0f);

  auto *const refresh = new Button("刷新二维码", actions);
  refresh->set_variant(ButtonVariant::Primary);
  refresh->set_fixed_height(40.0f);
  refresh->set_min_width(0.0f);
}

Button &pages::ProfileQr::back_button() const {
  return *back_;
}
