#include <android/log.h>
#include <android_native_app_glue.h>
#include <cstdlib>
#include <unistd.h>

import yuri.platform.android;

/** 应用的无参 main，由构建系统在 Android 上重命名。 */
int yuri_main();

/** 在 C++ 全局对象打开相对路径的文件之前，切换到 Activity 准备的目录。 */
__attribute__((constructor(101))) static void enter_files_directory() {
  const char *const path = std::getenv("YURI_FILES_DIR");
  if (path == nullptr || ::chdir(path) != 0) {
    __android_log_assert(nullptr, "YuriMusic", "无法进入应用私有目录");
  }
}

/**
 * 在 NativeActivity 的事件循环线程执行应用入口。
 * @param app 当前 Activity 的原生状态
 */
void android_main(android_app *const app) {
  yuri::platform::android::set_application(app);
  yuri_main();
  yuri::platform::android::set_application(nullptr);
  if (app->destroyRequested) return;

  // 主动退出时 finish 是异步的，主线程仍会等待胶水线程确认暂停、停止和销毁。
  ANativeActivity_finish(app->activity);
  while (!app->destroyRequested) {
    void *data = nullptr;
    const int id = ALooper_pollOnce(-1, nullptr, nullptr, &data);
    if (id == LOOPER_ID_MAIN || id == LOOPER_ID_INPUT) {
      auto *const source = static_cast<android_poll_source *>(data);
      source->process(app, source);
    }
  }
}
