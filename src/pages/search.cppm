//
// Created by yuri on 2026/2/7.
//
export module pages:search;

import std;
import yuri.ui;
import yuri.graphics;

using namespace yuri;

using namespace ui;
using namespace graphics;

export namespace pages {

class SearchPage : public Widget {
public:
  // 创建搜索页面
  explicit SearchPage(Widget *parent = nullptr);

  /**
   * 初始化ui
   */
  void setup_ui();
};

SearchPage::SearchPage(Widget *parent) : Widget(parent) {
  setup_ui();
}

void SearchPage::setup_ui() {
  using namespace dsl;
  VBox()(
    Label("搜索")
      .content_align(layout::Alignment::Center)
      .size(24)
      .color(colors::black)
  )
  .mount(this);
}

} // namespace pages
