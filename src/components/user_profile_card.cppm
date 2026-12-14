export module components:user_profile_card;

import yuri.ui;
import yuri.ui.dsl;
import store;

using namespace yuri;

using namespace ui::layout;
using ui::Widget;
using namespace ui::components;

export namespace components {

/** 横向展示侧栏顶部的头像和昵称。 */
class UserProfileCard final : public Widget {
public:
  /**
   * 创建侧栏账号资料行。
   * @param parent 侧栏容器
   */
  explicit UserProfileCard(Widget *parent);
};

} // namespace components

components::UserProfileCard::UserProfileCard(Widget *parent) : Widget(parent) {
  namespace dsl = ui::dsl;
  auto &profile = *store::user_profile_store;
  const auto &colors = ui::theme::theme().colors;
  set_fixed_height(54.0f);

  dsl::HBox(Alignment::Left)
    .spacing(10)
    .children(
      dsl::Avatar(34, 2)
        .align(Alignment::CenterLeft)
        .margin(Insets::from_left(2))
        .fallback("音")
        .colors(colors.avatar_ring, colors.avatar_surface, colors.text_muted)
        .image(profile.avatar_image),
      dsl::Label("未登录")
        .size(14)
        .color(0xff161c26)
        .align(Alignment::CenterLeft)
        .content_align(Alignment::CenterLeft)
        .text(profile.nick_name)
    )
    .mount(this);
}
