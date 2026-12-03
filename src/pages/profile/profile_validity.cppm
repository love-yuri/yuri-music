export module pages:profile_validity;

import yuri.ui;
import yuri.ui.dsl;

using namespace ui::layout;
using namespace ui::widgets;

export namespace pages {

/** 组合有效期文字和进度条。 */
class ProfileValidity final : public Border {
public:
  /**
   * 创建登录有效期区块。
   * @param parent 父控件
   */
  explicit ProfileValidity(Widget *parent);
};

} // namespace pages

pages::ProfileValidity::ProfileValidity(Widget *parent) : Border(parent) {
  set_variant(CardVariant::Inset);

  auto *const content = new Widget(this);
  auto *const column = new VBoxLayout(VerticalAlignment::Top);
  column->set_spacing(6.0f);
  content->set_layout(column);

  const auto &colors = ui::theme::theme().colors; // 主题颜色令牌

  auto *const heading = new Widget(content);
  auto *const row = new HBoxLayout();
  row->set_spacing(8.0f);
  heading->set_layout(row);
  auto *const title = new Label("登录有效期", heading);
  title->set_style({ .font_size = 13.0f, .color = colors.text_title });
  title->set_context_alignment(Alignment::CenterLeft);
  auto *const remaining = new Label("剩余 —", heading);
  remaining->set_style({ .font_size = 12.0f, .color = colors.text_muted });
  remaining->set_context_alignment(Alignment::CenterRight);
  remaining->set_horizontal_alignment(HorizontalAlignment::Right);

  auto *const status = new Label("登录后查看", content);
  status->set_role(LabelRole::Body);
  status->set_context_alignment(Alignment::CenterLeft);
  auto *const progress = new ProgressBar(content);
  progress->set_colors(colors.track, colors.accent);
  progress->set_margin(Insets::from_top(4.0f));

  auto *const details = new Widget(content);
  details->set_layout(new HBoxLayout());
  auto *const start = new Label("生效日期 —", details);
  start->set_style({ .font_size = 12.0f, .color = colors.text_muted });
  start->set_context_alignment(Alignment::CenterLeft);
  auto *const used = new Label("已使用 —", details);
  used->set_style({ .font_size = 12.0f, .color = colors.text_muted });
  used->set_context_alignment(Alignment::CenterRight);
}

export namespace pages {

/**
 * 创建登录有效期区块描述节点。
 * @return 描述节点
 */
ui::dsl::Node ProfileValidity() {
  return ui::dsl::custom("ProfileValidity", [](const ui::dsl::MountContext &ctx) -> Widget * {
    return new class ProfileValidity(ctx.parent);
  });
}

} // namespace pages
