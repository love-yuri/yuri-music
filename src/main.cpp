//
// Created by yuri on 2026/1/31.
//

import yuri.application;
import main_window;

/** 启动音乐主窗口和渲染性能监测窗口。 */
int main() {
  Application::init();

  MainWindow window;
  window.show();

  Application::exec();
}
