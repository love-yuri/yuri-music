# Android 交叉编译工具链包装：在 NDK 工具链基础上修正 CMake 的 import std 探测。
# 用法：
#   cmake -S . -B build/android-arm64 -G Ninja \
#     -DCMAKE_TOOLCHAIN_FILE=cmake/android-toolchain.cmake \
#     -DANDROID_ABI=arm64-v8a -DANDROID_PLATFORM=android-34
# 需要 NDK r30+ 与 CMake 4.0+。

find_file(YURI_ANDROID_NDK_HINT NAMES android.toolchain.cmake
  PATHS "$ENV{ANDROID_NDK_HOME}/build/cmake" "$ENV{ANDROID_NDK_ROOT}/build/cmake"
        "$ENV{ANDROID_NDK}/build/cmake" "/opt/android-ndk/build/cmake"
  NO_DEFAULT_PATH)
if(NOT YURI_ANDROID_NDK_HINT)
  file(GLOB _ndk_candidates
    "$ENV{ANDROID_HOME}/ndk/*/build/cmake/android.toolchain.cmake"
    "$ENV{ANDROID_SDK_ROOT}/ndk/*/build/cmake/android.toolchain.cmake"
    "$ENV{HOME}/Android/Sdk/ndk/*/build/cmake/android.toolchain.cmake")
  if(_ndk_candidates)
    list(SORT _ndk_candidates COMPARE NATURAL ORDER DESCENDING)
    list(GET _ndk_candidates 0 YURI_ANDROID_NDK_HINT)
  endif()
endif()
if(NOT YURI_ANDROID_NDK_HINT)
  message(FATAL_ERROR "未找到 Android NDK，请设置 ANDROID_NDK_HOME 或 ANDROID_NDK_ROOT")
endif()
get_filename_component(_yuri_ndk_cmake_dir "${YURI_ANDROID_NDK_HINT}" DIRECTORY)
get_filename_component(_yuri_ndk_root "${_yuri_ndk_cmake_dir}" DIRECTORY)
get_filename_component(_yuri_ndk_root "${_yuri_ndk_root}" DIRECTORY)

if(NOT DEFINED ANDROID_ABI)
  set(ANDROID_ABI "arm64-v8a" CACHE STRING "Android ABI")
endif()
if(NOT DEFINED ANDROID_PLATFORM)
  set(ANDROID_PLATFORM "android-34" CACHE STRING "Android platform")
endif()

include("${_yuri_ndk_root}/build/cmake/android.toolchain.cmake")

set(YURI_ANDROID_NDK "${_yuri_ndk_root}" CACHE PATH "Android NDK 根目录")
set(YURI_ANDROID_API_LEVEL "${ANDROID_PLATFORM_LEVEL}" CACHE STRING "Android API 级别")

# 使用带目标三元组前缀的编译器包装脚本，让 CMake 探测标准库时也按 Android 目标运行
if(ANDROID_ABI STREQUAL "arm64-v8a")
  set(_yuri_abi_prefix "aarch64-linux-android")
elseif(ANDROID_ABI STREQUAL "x86_64")
  set(_yuri_abi_prefix "x86_64-linux-android")
elseif(ANDROID_ABI STREQUAL "armeabi-v7a")
  set(_yuri_abi_prefix "armv7a-linux-androideabi")
elseif(ANDROID_ABI STREQUAL "x86")
  set(_yuri_abi_prefix "i686-linux-android")
else()
  message(FATAL_ERROR "不支持的 Android ABI: ${ANDROID_ABI}")
endif()
set(_yuri_clang_prefix
  "${ANDROID_TOOLCHAIN_ROOT}/bin/${_yuri_abi_prefix}${ANDROID_PLATFORM_LEVEL}")
set(_yuri_c_compiler "${_yuri_clang_prefix}-clang")
set(_yuri_cxx_compiler "${_yuri_clang_prefix}-clang++")
set(CMAKE_C_COMPILER "${_yuri_c_compiler}" CACHE FILEPATH "C compiler" FORCE)
set(CMAKE_CXX_COMPILER "${_yuri_cxx_compiler}" CACHE FILEPATH "C++ compiler" FORCE)
# NDK 工具链在先前设置了同名普通变量，这里同步覆盖当前作用域，避免缓存与普通变量不一致
set(CMAKE_C_COMPILER "${_yuri_c_compiler}")
set(CMAKE_CXX_COMPILER "${_yuri_cxx_compiler}")

set(_yuri_prebuilt "${ANDROID_TOOLCHAIN_ROOT}")
set(_yuri_modules_json "${CMAKE_BINARY_DIR}/yuri-libc++.modules.json")
file(WRITE "${_yuri_modules_json}"
"{
  \"version\": 1,
  \"revision\": 1,
  \"modules\": [
    {
      \"logical-name\": \"std\",
      \"source-path\": \"${_yuri_prebuilt}/share/libc++/v1/std.cppm\",
      \"is-std-library\": true,
      \"local-arguments\": {
        \"system-include-directories\": [\"${_yuri_prebuilt}/share/libc++/v1\"]
      }
    },
    {
      \"logical-name\": \"std.compat\",
      \"source-path\": \"${_yuri_prebuilt}/share/libc++/v1/std.compat.cppm\",
      \"is-std-library\": true,
      \"local-arguments\": {
        \"system-include-directories\": [\"${_yuri_prebuilt}/share/libc++/v1\"]
      }
    }
  ]
}
")
set(CMAKE_CXX_STDLIB_MODULES_JSON "${_yuri_modules_json}" CACHE FILEPATH "" FORCE)

# Bionic 的 fortify 与 ctype 静态内联函数不能被 libc++ 的 std 模块导出
string(APPEND CMAKE_CXX_FLAGS " -U_FORTIFY_SOURCE -D__BIONIC_CTYPE_INLINE=inline")
