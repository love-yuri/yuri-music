export module components:player_bar_actions;

import yuri.graphics;
import yuri.ui;
import yuri.core;
import :player_bar_style;

using namespace yuri;

using namespace graphics;
using namespace ui::layout;
using ui::Widget;
using namespace ui::components;

namespace controls::player_bar {

/** 可在播放器栏切换选中状态的歌词按钮。 */
class LyricsButton : public Button {
public:
  /**
   * 创建歌词按钮。
   * @param parent 父控件
   */
  explicit LyricsButton(Widget *parent);

  static constexpr float kSize = 32.0f; // 歌词按钮边长

  /**
   * 更新选中状态和按钮样式。
   * @param active 桌面歌词是否显示
   */
  void set_active(bool active);

private:
  /** 根据当前选中状态应用样式。 */
  void update_style();

  bool selected_ = false; // 是否选中歌词按钮
};

} // namespace controls::player_bar

export namespace controls::player_bar {

/** 播放栏右侧的附加操作。 */
class PlayerActions : public Widget {
public:
  /**
   * 创建靠右对齐的操作区域。
   * @param parent 父控件
   */
  explicit PlayerActions(Widget *parent);

  Signal<> lyrics_clicked; // 桌面歌词开关点击

  /**
   * 同步桌面歌词开关的选中状态。
   * @param active 桌面歌词是否显示
   */
  void set_lyrics_active(bool active) const;

  /** 根据可用空间显示歌词按钮。 */
  void layout_children() override;

private:
  LyricsButton *lyrics_; // 歌词按钮
};

} // namespace controls::player_bar

using namespace controls::player_bar;

LyricsButton::LyricsButton(Widget *parent) : Button("词", parent) {
  set_fixed_size(kSize, kSize);
  set_vertical_alignment(VerticalAlignment::Center);
  render_text_.set_font(font::bold_font());
  update_style();
}

void LyricsButton::set_active(const bool active) {
  if (selected_ == active) return;
  selected_ = active;
  update_style();
}

void LyricsButton::update_style() {
  const ButtonStyle normal {
    .background = selected_ ? kAccent : colors::transparent,
    .border = selected_ ? kAccent : kTextMuted,
    .foreground = selected_ ? colors::white : kTextPrimary,
    .padding = Insets(0.0f),
    .border_width = 1.0f,
    .radius = 7.0f,
    .font_size = 19.0f,
  };
  auto hover = normal;
  hover.background = selected_ ? kAccentHot : from_argb(18, 54, 65, 82);
  hover.border = selected_ ? kAccentHot : kTextSecondary;
  set_style({ .normal = normal, .hovered = hover, .pressed = hover, .disabled = normal });
}

PlayerActions::PlayerActions(Widget *parent) : Widget(parent), lyrics_(new LyricsButton(this)) {
  set_layout(new HBoxLayout(HorizontalAlignment::Right));
  // 选中状态由桌面歌词窗口的显示状态决定，这里只转发点击
  forwarded_signal(lyrics_->clicked, lyrics_clicked);
}

void PlayerActions::set_lyrics_active(const bool active) const {
  lyrics_->set_active(active);
}

void PlayerActions::layout_children() {
  lyrics_->set_visible(ui::supports_multiple_windows() && width() >= LyricsButton::kSize);
  Widget::layout_children();
}
