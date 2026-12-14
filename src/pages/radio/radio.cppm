//
// Created by yuri on 2026/11/28.
//

export module pages:radio;

import yuri.ui;

using namespace yuri;

using ui::Widget;
using namespace ui::components;
using namespace ui::layout;

namespace pages {

export class RadioPage : public Border {
public:
  /**
   * 创建电台页面。
   * @param parent 父控件
   */
  explicit RadioPage(Widget *parent);

private:
  Widget *content_ = new Widget(this);                              // 承载布局的内容容器
  VBoxLayout *layout_ = new VBoxLayout(VerticalAlignment::Stretch); // 内容的垂直布局
  Label *title_ = new Label("电台", content_);                      // 页面标题
  Label *subtitle_ = new Label("猜你喜欢", content_);               // 页面副标题
  ScrollArea *song_list_ = new ScrollArea(content_);                // 歌曲列表

  /**
   * 初始化页面布局。
   */
  void setup_ui();
};

RadioPage::RadioPage(Widget *parent) : Border(parent) {
  setup_ui();
}

void RadioPage::setup_ui() {
  content_->set_layout(layout_);
  set_padding(10);

  // 标题
  title_->set_vertical_alignment(VerticalAlignment::Top);

  // 副标题
  subtitle_->set_font_size(36);
  subtitle_->set_vertical_alignment(VerticalAlignment::Top);

  // 列表
  song_list_->set_spacing(2);
}

} // namespace pages
