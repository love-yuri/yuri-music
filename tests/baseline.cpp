// 仅在基准测试临时副本中替换旧项目入口。
import std;
import yuri.application;
import yuri.ui;
import yuri.graphics;
import yuri.graphics.rhi;
import main_window;
import player;
import models;
#include "silence.hpp"
#include "render_bench.hpp"

int main() {
  try {
    yuri::Application::create([](const yuri::Application &) {
      run_benchmark();
    });
  } catch (const std::exception &error) {
    std::ofstream("bench.log") << error.what();
    return 1;
  }
  return 0;
}
