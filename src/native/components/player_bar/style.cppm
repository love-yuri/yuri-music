export module components:player_bar_style;

import std;
import yuri.graphics;
import yuri.ui;

using namespace yuri;
using namespace graphics;
using namespace ui::components;
using ui::layout::Insets;

export namespace controls::player_bar {

/**
 * 统一时间和音量标签的字号与主题色。
 * @param label 播放栏辅助文字
 */
void style_caption(Label &label) {
  label.set_style_override([](LabelStyle &style, const ui::theme::Theme &theme) {
    style = { 12.f, theme.colors.text_body };
  });
}

/**
 * 次要按钮的悬停底色居中，窄窗下不超出点击区域。
 * @param bounds 按钮本地边界
 * @return 底色区域
 */
Rect action_background(const Rect bounds) {
  constexpr float kSize = 28.f; // 悬停底色边长
  return bounds.make_inset(
    std::max(0.f, (bounds.width() - kSize) * .5f), std::max(0.f, (bounds.height() - kSize) * .5f)
  );
}

/**
 * 播放栏按钮共享的四态样式。
 * @param palette 当前主题配色
 * @param primary 是否为圆形播放主按钮
 * @param foreground 透明底时的前景色
 * @param font_size 文字按钮字号
 */
ButtonStyles player_button_styles(
  const ui::theme::ColorTokens &palette,
  const bool primary,
  const Color foreground,
  const float font_size = 16.f
) {
  const ButtonStyle normal {
    .background = primary ? palette.accent : colors::transparent,
    .border = colors::transparent,
    .foreground = primary ? palette.accent_fg : foreground,
    .padding = Insets(0.f),
    .border_width = 0.f,
    .radius = primary ? 21.f : 6.f,
    .font_size = font_size,
  };
  ButtonStyles styles { normal, normal, normal, normal };
  styles.hovered.background = primary ? palette.accent_hover : palette.avatar_surface;
  styles.pressed.background = primary ? palette.accent_pressed : palette.surface_pressed;
  return styles;
}

} // namespace controls::player_bar
