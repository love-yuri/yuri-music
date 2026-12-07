//
// Created by yuri on 2026/1/31.
//

import main_window;
import yuri.glfw;
import store;

/** 启动音乐主窗口及应用事件循环。 */
int main() {
  glfw::Application app;
  MainWindow window;
  window.show();
  app.add(&window);
  store::user_profile_store->reload();
  app.run();
}
