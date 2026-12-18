cmake_minimum_required(VERSION 4.0)

include(libs/pixel-journey/cmake/toolchain.cmake)
include(libs/pixel-journey/cmake/cxx_modules.cmake)

# 项目已主动启用 import std 实验性开关（见 cxx_modules.cmake）。
# CMake 4.4+ 会在生成阶段就 import std 给出实验性警告，故需在顶层作用域永久屏蔽；
# 该警告使用根作用域记录的状态，不能放进 include()/block() 等诊断作用域里。
if(CMAKE_VERSION VERSION_GREATER_EQUAL "4.4")
    cmake_diagnostic(SET CMD_EXPERIMENTAL IGNORE)
endif()

project(yuri-music LANGUAGES C CXX)
include(cmake/android.cmake)

# 收集模块文件
file(GLOB_RECURSE CXX_MODULES CONFIGURE_DEPENDS
    ${CMAKE_CURRENT_SOURCE_DIR}/src/*.cppm
    ${CMAKE_CURRENT_SOURCE_DIR}/libs/sqlite.cppm
    ${CMAKE_CURRENT_SOURCE_DIR}/libs/bass24.cppm
)

if(ANDROID)
    set(native_glue "${CMAKE_ANDROID_NDK}/sources/android/native_app_glue")
    add_library(${PROJECT_NAME} SHARED src/main.cpp libs/sqlite3/sqlite3.c
        android/entry.cpp "${native_glue}/android_native_app_glue.c")
    target_include_directories(${PROJECT_NAME} PRIVATE "${native_glue}")
    set_source_files_properties(src/main.cpp PROPERTIES COMPILE_DEFINITIONS main=yuri_main)
    set_target_properties(${PROJECT_NAME} PROPERTIES OUTPUT_NAME yuri_music)
else()
    add_executable(${PROJECT_NAME} src/main.cpp libs/sqlite3/sqlite3.c)
endif()

# 配置模块支持
target_sources(${PROJECT_NAME}
    PUBLIC
    FILE_SET cxx_modules TYPE CXX_MODULES FILES
    ${CXX_MODULES}
)

# 链接所需依赖
include(cmake/yuri-lib.cmake)
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    # pixel-journey 子目录内的 find_package(PkgConfig) 只作用于子作用域，顶层需单独调用
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(GIO REQUIRED IMPORTED_TARGET gio-2.0)
    target_link_libraries(${PROJECT_NAME} PRIVATE PkgConfig::GIO)

    add_executable(yuri-music-waybar src/tools/waybar_lyrics_client.cpp)
    set_target_properties(yuri-music-waybar PROPERTIES CXX_SCAN_FOR_MODULES OFF CXX_MODULE_STD OFF)
    target_link_libraries(yuri-music-waybar PRIVATE PkgConfig::GIO)
    add_dependencies(${PROJECT_NAME} yuri-music-waybar)
endif()
include(cmake/bass.cmake)
include(cmake/qq-music-api.cmake)
include(cmake/ico.cmake)
