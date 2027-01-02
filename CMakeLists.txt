cmake_minimum_required(VERSION 4.0)

if(NOT CMAKE_CONFIGURATION_TYPES AND NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

# CMake 4.4 起允许在根作用域关闭 import std 的实验性提示。
if(COMMAND cmake_diagnostic)
  cmake_diagnostic(SET CMD_EXPERIMENTAL IGNORE)
endif()

set(YURI_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/libs/pixel-journey")

include("${YURI_SOURCE_DIR}/cmake/toolchain.cmake")
include("${YURI_SOURCE_DIR}/cmake/cxx_modules.cmake")
include("${YURI_SOURCE_DIR}/cmake/yuri-ui-views.cmake")

project(yuri-music LANGUAGES C CXX)
include(cmake/android.cmake)

option(YURI_MUSIC_VERIFY "用离线 UI 和数据回归测试入口替换 main" OFF)
if(YURI_MUSIC_VERIFY)
  set(BUILD_TESTING ON)
  set(test_sources tests/verify.cpp tests/win_memory.cpp)
  # 测试允许以 mode=ro 附加只读数据库，发行版保留项目原来的 SQLite 配置。
  set_source_files_properties(libs/sqlite3/sqlite3.c PROPERTIES COMPILE_DEFINITIONS SQLITE_USE_URI=1)
  enable_testing()
  file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/qa")
  add_test(NAME music-offline COMMAND yuri-music WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/qa")
  set_tests_properties(music-offline PROPERTIES TIMEOUT 60)
else()
  set(view_entry MAIN)
endif()
if(ANDROID)
  set(native_glue "${CMAKE_ANDROID_NDK}/sources/android/native_app_glue")
  add_library(${PROJECT_NAME} SHARED ${test_sources} libs/sqlite3/sqlite3.c
    android/entry.cpp "${native_glue}/android_native_app_glue.c")
  target_include_directories(${PROJECT_NAME} PRIVATE "${native_glue}")
  set_target_properties(${PROJECT_NAME} PROPERTIES OUTPUT_NAME yuri_music)
else()
  add_executable(${PROJECT_NAME} ${test_sources} libs/sqlite3/sqlite3.c)
endif()

file(GLOB_RECURSE app_modules CONFIGURE_DEPENDS src/*.cppm libs/bass24.cppm libs/sqlite.cppm)
list(FILTER app_modules EXCLUDE REGEX "/generated/")
if(app_modules)
  target_sources(yuri-music PRIVATE FILE_SET app_modules TYPE CXX_MODULES BASE_DIRS src libs FILES ${app_modules})
endif()
include(cmake/yuri-lib.cmake)
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  # pixel-journey 子目录内的 find_package(PkgConfig) 只作用于子作用域，顶层需单独调用
  find_package(PkgConfig REQUIRED)
  pkg_check_modules(GIO REQUIRED IMPORTED_TARGET gio-2.0)
  target_link_libraries(${PROJECT_NAME} PRIVATE PkgConfig::GIO)

  add_executable(yuri-music-waybar src/native/platform/waybar_lyrics_client.cpp)
  set_target_properties(yuri-music-waybar PROPERTIES CXX_SCAN_FOR_MODULES OFF CXX_MODULE_STD OFF)
  target_link_libraries(yuri-music-waybar PRIVATE PkgConfig::GIO)
  add_dependencies(${PROJECT_NAME} yuri-music-waybar)
endif()
include(cmake/bass.cmake)
include(cmake/qq-music-api.cmake)
include(cmake/ico.cmake)

# 框架作为子项目时默认跳过预览器，按需单独构建。
if(NOT ANDROID AND NOT TARGET yuri-ui-preview AND EXISTS "${YURI_SOURCE_DIR}/preview/CMakeLists.txt")
  add_subdirectory("${YURI_SOURCE_DIR}/preview" preview EXCLUDE_FROM_ALL)
endif()

yuri_add_views(yuri-music
  ${view_entry}
  FILES
    src/app.vue
    src/components/layout/title_bar.vue
    src/pages/detail.vue
    src/pages/desktop_lyrics.vue
    src/pages/performance.vue
  ROOT "${CMAKE_CURRENT_SOURCE_DIR}/src"
  METADATA "${YURI_SOURCE_DIR}/metadata/yuri-ui.json"
)
if(ANDROID AND NOT YURI_MUSIC_VERIFY)
  get_target_property(music_entry yuri-music YUC_GENERATED_MAIN)
  set_source_files_properties("${music_entry}" PROPERTIES COMPILE_DEFINITIONS main=yuri_main)
endif()
