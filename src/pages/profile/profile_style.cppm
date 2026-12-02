export module pages:profile_style;

import std;
import yuri.skia;
import yuri.ui;

using namespace skia;
using namespace ui::layout;
using namespace ui::widgets;

export namespace pages::profile_style {

constexpr SkColor kPage = 0x68ffffff;   // 页面半透明底色
constexpr SkColor kCard = 0xbaffffff;   // 资料卡底色
constexpr SkColor kInset = 0xbfedf1f7;  // 有效期信息底色
constexpr SkColor kTitle = 0xff141a24;  // 标题和主要文字
constexpr SkColor kMuted = 0xff536175;  // 辅助文字
constexpr SkColor kAccent = 0xffc52a55; // 主操作及有效期进度

/**
 * 在页面布局中创建统一的单行文字。
 * @param parent 父控件
 * @param text 初始文字
 * @param size 字号
 * @param color 文字颜色
 * @param alignment 内容对齐方式
 * @return 新建的文字控件
 */
Label *make_label(
  Widget *parent,
  const std::string_view text,
  const float size,
  const SkColor color,
  const Alignment alignment
) {
  auto *const label = new Label(text, parent);
  label->set_font_size(size);
  label->set_color(color);
  label->set_context_alignment(alignment);
  return label;
}

/**
 * 创建个人信息页的主操作或次操作样式。
 * @param primary 是否为主操作
 * @return 按钮各个交互状态的样式
 */
ButtonStyles button_styles(const bool primary) {
  const ButtonStyle normal {
    .background = primary ? kAccent : 0xaaffffff,
    .border = primary ? skia_colors::transparent : 0xffd9e1eb,
    .foreground = primary ? skia_colors::white : kTitle,
    .border_width = primary ? 0.0f : 1.0f,
    .radius = 12.0f,
  };
  ButtonStyles styles { normal, normal, normal, normal };
  styles.hovered.background = primary ? 0xffae2148 : 0xeeffffff;
  styles.pressed.background = primary ? 0xff96203e : 0xffe0e7ef;
  styles.disabled.background = 0xffe6eaf0;
  styles.disabled.foreground = kMuted;
  return styles;
}

} // namespace pages::profile_style
