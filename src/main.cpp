//
// Created by yuri on 2026/1/31.
//

import yuri.application;
import main_window;

using namespace yuri;

/** 启动音乐主窗口。 */
int main() {
  Application::init();

  {
    MainWindow window;
    window.show();
    Application::exec();
  }

  Application::shutdown();
  return 0;
}
