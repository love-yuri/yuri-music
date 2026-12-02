export module pages:profile_validity;

import yuri.ui;
import :profile_style;

using namespace ui::layout;
using namespace ui::widgets;
using namespace pages::profile_style;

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
  set_radius(16.0f);
  set_background(kInset);
  set_padding(Insets(16.0f, 14.0f));

  auto *const content = new Widget(this);
  auto *const column = new VBoxLayout(VerticalAlignment::Top);
  column->set_spacing(6.0f);
  content->set_layout(column);

  auto *const heading = new Widget(content);
  auto *const row = new HBoxLayout();
  row->set_spacing(8.0f);
  heading->set_layout(row);
  make_label(heading, "登录有效期", 13.0f, kTitle, Alignment::CenterLeft);
  auto *const remaining = make_label(heading, "剩余 —", 12.0f, kMuted, Alignment::CenterRight);
  remaining->set_horizontal_alignment(HorizontalAlignment::Right);

  make_label(content, "登录后查看", 15.0f, kMuted, Alignment::CenterLeft);
  auto *const progress = new ProgressBar(content);
  progress->set_colors(0xffd6deea, kAccent);
  progress->set_margin(Insets::from_top(4.0f));

  auto *const details = new Widget(content);
  details->set_layout(new HBoxLayout());
  make_label(details, "生效日期 —", 12.0f, kMuted, Alignment::CenterLeft);
  make_label(details, "已使用 —", 12.0f, kMuted, Alignment::CenterRight);
}
