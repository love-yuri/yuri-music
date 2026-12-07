export module pages:profile_validity;

import yuri.ui;
import yuri.ui.dsl;
import std;

using namespace ui::layout;
using namespace ui::widgets;

export namespace pages {

/** 显示登录凭证的剩余有效期。 */
class ProfileValidity final : public Border {
public:
  /**
   * 创建登录有效期区块。
   * @param parent 父控件
   */
  explicit ProfileValidity(Widget *parent);

  /**
   * 更新剩余有效期文案。
   * @param text 剩余有效期文案
   */
  void set_remaining_text(std::string_view text) const;

private:
  Label *remaining_; // 剩余有效期文案
};

} // namespace pages

pages::ProfileValidity::ProfileValidity(Widget *parent) : Border(parent) {
  namespace dsl = ui::dsl;
  set_variant(CardVariant::Inset);

  const auto &colors = ui::theme::theme().colors;
  dsl::mount_into(
    *this,
    dsl::HBox().spacing(8).children(
      dsl::Label("登录有效期")
        .size(13)
        .color(colors.text_title)
        .content_align(Alignment::CenterLeft),
      dsl::Label("登录后查看")
        .size(12)
        .color(colors.text_muted)
        .content_align(Alignment::CenterRight)
        .halignment(HorizontalAlignment::Right)
        .ref(remaining_)
    )
  );
}

void pages::ProfileValidity::set_remaining_text(const std::string_view text) const {
  remaining_->set_text(text);
}

export namespace pages {

/**
 * 创建登录有效期区块的自定义节点。
 * @return 自定义节点
 */
ui::dsl::Custom profile_validity() {
  return ui::dsl::custom([](Widget &parent) {
    return new ProfileValidity(&parent);
  });
}

} // namespace pages
