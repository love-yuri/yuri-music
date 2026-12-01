//
// Created by yuri on 2026/2/7.
//
export module pages:settings;

import std;
import yuri.ui;
import yuri.skia;

using namespace ui::layout;
using namespace ui::widgets;
using namespace ui::render;
using namespace skia;

export namespace pages {

class SettingsPage : public Border {

public:
  // 创建设置页面
  explicit SettingsPage(Widget *parent = nullptr);

};

SettingsPage::SettingsPage(Widget *parent) : Border(parent) {

}

} // namespace pages
