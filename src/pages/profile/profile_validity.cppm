export module pages:profile_validity;

import yuri.ui;
import yuri.ui.dsl;
import yuri.graphics;
import :settings_style;
import std;

using namespace yuri;

using namespace ui::layout;
using ui::Widget;
using namespace ui::components;

export namespace pages {

/** 登录有效期行：顶部有分隔线，左侧是标题，右侧是剩余时间和刷新按钮。 */
class ProfileValidity final : public Border {
public:
  /**
   * 创建登录有效期行。
   * @param parent 父控件
   */
  explicit ProfileValidity(Widget *parent);

  /** 获取刷新有效期的按钮。 */
  [[nodiscard]] Button &refresh_button() const noexcept {
    return *refresh_;
  }

  /**
   * 更新剩余有效期文案。
   * @param text 剩余有效期文案
   */
  void set_remaining_text(std::string_view text) const;

  /**
   * 绘制顶部分隔线、行背景和子控件。
   * @param canvas 目标画布
   */
  void paint(Canvas *canvas) override;

private:
  Label *remaining_; // 剩余有效期文案
  Button *refresh_;  // 刷新有效期按钮
};

} // namespace pages

pages::ProfileValidity::ProfileValidity(Widget *parent) : Border(parent) {
  namespace dsl = ui::dsl;
  const auto &colors = ui::theme::theme().colors;
  set_padding(Insets(settings_style::kRowInset, settings_style::kRowPadding));

  // 横向内容作为子节点挂载，由 Border 按行内留白排列
  dsl::mount_into(
    *this,
    dsl::HBox()
      .spacing(settings_style::kRowSpacing)
      .children(
        dsl::Label("登录有效期")
          .size(settings_style::kRowTitleSize)
          .color(colors.text_title)
          .content_align(Alignment::CenterLeft)
          .flex(0),
        dsl::Label("登录后查看")
          .size(settings_style::kBodySize)
          .color(colors.text_muted)
          .content_align(Alignment::CenterRight)
          .flex(1)
          .ref(remaining_),
        dsl::Button("刷新").ref(refresh_).flex(0)
      )
  );
}

void pages::ProfileValidity::set_remaining_text(const std::string_view text) const {
  remaining_->set_text(text);
}

void pages::ProfileValidity::paint(Canvas *canvas) {
  draw_separator(canvas, 0.0f, width());
  Border::paint(canvas);
}

export namespace pages {

/**
 * 创建登录有效期行的自定义节点。
 * @return 自定义节点
 */
ui::dsl::Custom profile_validity() {
  return ui::dsl::custom([](Widget &parent) {
    return new ProfileValidity(&parent);
  });
}

} // namespace pages
