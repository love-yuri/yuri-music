//
// Created by yuri on 2026/1/31.
//

import main_window;
import yuri.glfw;
import store;

/** 启动音乐主窗口及应用事件循环。 */
int main() {
  store::user_profile_store.reload();
  glfw::Application app;
  MainWindow window;
  window.show();
  app.add(&window);
  app.run();
}
