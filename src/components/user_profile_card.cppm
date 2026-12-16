export module components:user_profile_card;

import yuri.ui;
import yuri.ui.dsl;
import store;

using namespace yuri;

using namespace ui::layout;
using ui::Widget;

constexpr float kProfileAvatarSize = 28.0f; // 头像直径，与窗口按钮悬停底板等高
constexpr float kProfileAvatarRing = 2.0f;  // 头像外环宽度
constexpr float kProfileGap = 8.0f;         // 头像与文字间距
constexpr float kProfileNameSize = 17.0f;   // 昵称字号

export namespace components {

/** 在标题栏或侧栏顶部单行展示头像和昵称。 */
class UserProfileCard final : public Widget {
public:
  /**
   * 创建账号资料行，可作为标题栏左侧插件，也可放入侧栏。
   * @param parent 父控件，空指针表示由标题栏或其他容器接管
   */
  explicit UserProfileCard(Widget *parent = nullptr);
};

} // namespace components

components::UserProfileCard::UserProfileCard(Widget *const parent) : Widget(parent) {
  namespace dsl = ui::dsl;
  auto &profile = *store::user_profile_store;
  const auto &colors = ui::theme::theme().colors;
  set_fixed_height(kProfileAvatarSize);

  dsl::HBox(Alignment::Left)
    .spacing(kProfileGap)(
      dsl::Avatar(kProfileAvatarSize, kProfileAvatarRing)
        .align(Alignment::CenterLeft)
        .fallback("音")
        .colors(colors.avatar_ring, colors.avatar_surface, colors.text_muted)
        .source(profile.avatar_image),
      dsl::Label(profile.nick_name)
        .size(kProfileNameSize)
        .color(colors.text_title)
        .align(Alignment::CenterLeft)
        .content_align(Alignment::CenterLeft)
    )
    .mount(this);
}
