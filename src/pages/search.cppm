//
// Created by yuri on 2026/2/7.
//
export module pages:search;

import std;
import yuri.ui;
import yuri.graphics;

using namespace yuri;

using namespace ui::layout;
using ui::Widget;
using namespace ui::components;
using namespace ui::render;
using namespace graphics;

export namespace pages {

class SearchPage : public Widget {

public:
  // 创建搜索页面
  explicit SearchPage(Widget *parent = nullptr);

  // 更新标题布局
  void layout_children() override;
  // 绘制页面背景和标题
  void paint(Canvas *canvas) override;

private:
  RenderText render_text{"搜索"}; // 字体节点
};

SearchPage::SearchPage(Widget *parent) : Widget(parent) {
  render_text.set_alignment(Alignment::Center);
  render_text.set_color(colors::black);
  render_text.set_font_size(24);
}

void SearchPage::layout_children() {
  render_text.update(local_bounds());
}

void SearchPage::paint(Canvas *canvas) {
  Paint panel;
  panel.set_anti_alias(true);
  panel.set_color(from_argb(104, 255, 255, 255));
  canvas->draw_rect(local_bounds(), panel);
  render_text.draw(canvas);
}

} // namespace pages
