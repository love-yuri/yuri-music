export module components:user_profile_card;

import yuri.ui;

using namespace ui::layout;
using namespace ui::widgets;

export namespace components {

/** 侧栏中的账号入口，点击后打开个人信息页。 */
class UserProfileCard final : public Button {
public:
  /**
   * 创建头像和账号名称组成的侧栏按钮。
   * @param parent 侧栏容器
   */
  explicit UserProfileCard(Widget *parent);

  /**
   * 设置个人信息页是否为当前页面。
   * @param active 页面是否选中
   */
  void set_active(bool active);

  /** 更新按钮装饰和内容布局。 */
  void layout_children() override;

private:
  Border *content_; // 按钮内容容器
};

} // namespace components

components::UserProfileCard::UserProfileCard(Widget *parent) :
  Button("", parent), content_(new Border(this)) {
  content_->set_padding(Insets(8.0f, 0.0f));
  set_fixed_height(54.0f);
  set_active(false);
  auto *const items = new Widget(content_);
  auto *const row = new HBoxLayout();
  row->set_spacing(10.0f);
  items->set_layout(row);

  auto *const avatar = new Avatar(34.0f, 2.0f, items);
  avatar->set_vertical_alignment(VerticalAlignment::Center);
  avatar->set_fallback("音");
  avatar->set_style(avatar->make_style(ui::theme::theme()));

  auto *const name = new Label("个人信息", items);
  name->set_font_size(14.0f);
  name->set_color(0xff161c26);
  name->set_context_alignment(Alignment::CenterLeft);
}

void components::UserProfileCard::set_active(const bool active) {
  const ButtonStyle normal {
    .background = active ? 0xb6ffffff : 0x45ffffff,
    .border = active ? 0xffed9bb1 : 0x66ffffff,
    .radius = 12.0f,
  };
  ButtonStyles styles { normal, normal, normal, normal };
  styles.hovered.background = 0xc6ffffff;
  styles.pressed.background = 0xd6ffffff;
  set_style(styles);
}

void components::UserProfileCard::layout_children() {
  Button::layout_children();
  content_->set_geometry(local_bounds());
  Widget::layout_children();
}
