//
// Created by yuri on 2026/1/31.
//

import yuri.application;
import yuri.core;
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
  // 控件先失效，随后等待后台任务退出，避免静态资源析构时仍有任务使用它们。
  thread_manager->shutdown();
}
