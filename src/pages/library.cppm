export module pages:library;

import yuri.ui;

using namespace yuri;

using namespace ui::layout;
using ui::Widget;
using namespace ui::components;

export namespace pages {

/** 音乐库页面。 */
class LibraryPage final : public Border {
public:
  /**
   * 创建音乐库页面和账号入口。
   * @param parent 父控件
   */
  explicit LibraryPage(Widget *parent = nullptr);

  /** 获取通往 QQ 音乐账号设置的按钮。 */
  [[nodiscard]] Button &profile_button() const {
    return *profile_button_;
  }

private:
  Button *profile_button_; // QQ 音乐账号入口
};

LibraryPage::LibraryPage(Widget *parent) : Border(parent) {
  set_background(0x68ffffff);
  set_padding(Insets(28.0f, 24.0f));
  auto *const content = new Widget(this);
  auto *const column = new VBoxLayout(VerticalAlignment::Top);
  column->set_spacing(12.0f);
  content->set_layout(column);

  auto *const title = new Label("音乐库", content);
  title->set_context_alignment(Alignment::CenterLeft);
  title->set_color(0xff141a24);
  title->set_font_size(30.0f);
  title->set_preferred_height(42.0f);

  profile_button_ = new Button("QQ 音乐账号", content);
  profile_button_->set_horizontal_alignment(HorizontalAlignment::Left);
  profile_button_->set_preferred_size(140.0f, 40.0f);
}

} // namespace pages
