#!/usr/bin/env bash
# 构建 Android 版 yuri-music APK。
# 需要 JDK、Android NDK r30+；缺少的 Kotlin 编译器、SDK Platform 与 Build Tools 会自动下载。
# 可选环境变量：ANDROID_ABIS（默认 arm64-v8a）、ANDROID_HOME、ANDROID_NDK_HOME、
# ANDROID_JAR、BUILD_TOOLS、JAVA_HOME、KOTLINC、KEYSTORE。
set -euo pipefail

ROOT=$(cd "$(dirname "$0")/.." && pwd)
API_LEVEL=${ANDROID_PLATFORM_LEVEL:-34}
ABIS=${ANDROID_ABIS:-arm64-v8a}
JOBS=${JOBS:-$(nproc)}
BUILD_DIR="$ROOT/build/android-apk"
OUT_DIR="$ROOT/output/android"

find_ndk() {
  if [[ -n ${ANDROID_NDK_HOME:-} && -f $ANDROID_NDK_HOME/build/cmake/android.toolchain.cmake ]]; then
    echo "$ANDROID_NDK_HOME"
    return
  fi
  if [[ -n ${ANDROID_NDK_ROOT:-} && -f $ANDROID_NDK_ROOT/build/cmake/android.toolchain.cmake ]]; then
    echo "$ANDROID_NDK_ROOT"
    return
  fi
  if [[ -n ${ANDROID_NDK:-} && -f $ANDROID_NDK/build/cmake/android.toolchain.cmake ]]; then
    echo "$ANDROID_NDK"
    return
  fi
  for candidate in /opt/android-ndk "$HOME/Android/Sdk/ndk"/* "$HOME/Android/Sdk/ndk-bundle"; do
    if [[ -f $candidate/build/cmake/android.toolchain.cmake ]]; then
      echo "$candidate"
      return
    fi
  done
  echo "未找到 Android NDK（可设置 ANDROID_NDK_HOME）" >&2
  exit 1
}

NDK=$(find_ndk)
PREBUILT=$(find "$NDK/toolchains/llvm/prebuilt" -maxdepth 1 -mindepth 1 -type d | head -n 1)
LLVM_STRIP="$PREBUILT/bin/llvm-strip"

find_sdk() {
  if [[ -n ${ANDROID_HOME:-} ]]; then
    echo "$ANDROID_HOME"
    return
  fi
  if [[ -n ${ANDROID_SDK_ROOT:-} ]]; then
    echo "$ANDROID_SDK_ROOT"
    return
  fi
  if [[ -d $HOME/Android/Sdk ]]; then
    echo "$HOME/Android/Sdk"
    return
  fi
  if [[ -w /opt/android-sdk ]]; then
    echo "/opt/android-sdk"
    return
  fi
  echo "$ROOT/build/android-sdk"
}

SDK=$(find_sdk)
mkdir -p "$SDK/downloads"

download_sdk_zip() {
  local name=$1 url=$2 dest=$3
  local archive="$SDK/downloads/$name"
  if [[ ! -f $archive ]]; then
    echo "下载 Android SDK 组件 $name"
    curl -fL --retry 3 -o "$archive.part" "$url"
    mv "$archive.part" "$archive"
  fi
  rm -rf "$dest"
  mkdir -p "$dest"
  unzip -q -o "$archive" -d "$dest"
}

# 定位与编译目标兼容的 Platform
PLATFORM_JAR=${ANDROID_JAR:-}
if [[ -z $PLATFORM_JAR ]]; then
  best=""
  for jar in "$SDK"/platforms/android-*/android.jar; do
    [[ -f $jar ]] || continue
    api=$(basename "$(dirname "$jar")" | sed 's/^android-//')
    if [[ $api =~ ^[0-9]+$ ]] && (( api >= API_LEVEL )) && (( api > ${best:-0} )); then
      best=$api
      PLATFORM_JAR=$jar
    fi
  done
fi
if [[ -z ${PLATFORM_JAR:-} || ! -f $PLATFORM_JAR ]]; then
  download_sdk_zip platform-36.zip \
    https://dl.google.com/android/repository/platform-36_r02.zip "$SDK/platforms"
  PLATFORM_JAR=$(find "$SDK/platforms" -maxdepth 2 -name android.jar | sort | tail -n 1)
fi
if [[ ! -f ${PLATFORM_JAR:-} ]]; then
  echo "未找到 Android Platform JAR，请设置 ANDROID_JAR" >&2
  exit 1
fi

# 定位与构建工具
BUILD_TOOLS=${BUILD_TOOLS:-}
if [[ -z $BUILD_TOOLS ]]; then
  best=""
  for dir in "$SDK"/build-tools/*; do
    [[ -x $dir/aapt2 && -x $dir/zipalign && -f $dir/apksigner ]] || continue
    version=$(basename "$dir")
    if [[ $version =~ ^[0-9]+\. && $version > ${best:-0} ]]; then
      best=$version
      BUILD_TOOLS=$dir
    fi
  done
fi
if [[ -z ${BUILD_TOOLS:-} || ! -x $BUILD_TOOLS/aapt2 ]]; then
  download_sdk_zip build-tools-36.zip \
    https://dl.google.com/android/repository/build-tools_r36_linux.zip "$SDK/build-tools-download"
  extracted=$(find "$SDK/build-tools-download" -maxdepth 1 -mindepth 1 -type d | head -n 1)
  mkdir -p "$SDK/build-tools"
  rm -rf "$SDK/build-tools/36.0.0"
  mv "$extracted" "$SDK/build-tools/36.0.0"
  rmdir "$SDK/build-tools-download" 2>/dev/null || true
  BUILD_TOOLS="$SDK/build-tools/36.0.0"
fi
AAPT2="$BUILD_TOOLS/aapt2"
ZIPALIGN="$BUILD_TOOLS/zipalign"
APKSIGNER="$BUILD_TOOLS/apksigner"

if [[ -n ${JAVA_HOME:-} ]]; then
  export PATH="$JAVA_HOME/bin:$PATH"
fi
if ! command -v java >/dev/null 2>&1; then
  echo "未找到 java，请设置 JAVA_HOME" >&2
  exit 1
fi
if [[ -z ${KOTLINC:-} ]] && ! command -v kotlinc >/dev/null 2>&1; then
  kotlin_version=2.2.21
  kotlin_dir="$ROOT/build/kotlin-$kotlin_version"
  KOTLINC="$kotlin_dir/kotlinc/bin/kotlinc"
  if [[ ! -x $KOTLINC ]]; then
    mkdir -p "$kotlin_dir"
    curl -fL --retry 3 -o "$kotlin_dir/compiler.zip" \
      "https://github.com/JetBrains/kotlin/releases/download/v$kotlin_version/kotlin-compiler-$kotlin_version.zip"
    echo "a623871f1cd9c938946948b70ef9170879f0758043885bbd30c32f024e511714  $kotlin_dir/compiler.zip" | sha256sum -c -
    unzip -qo "$kotlin_dir/compiler.zip" -d "$kotlin_dir"
  fi
fi
KOTLINC=${KOTLINC:-kotlinc}
if ! command -v "$KOTLINC" >/dev/null 2>&1; then
  echo "未找到 kotlinc，请安装 Kotlin 命令行编译器或设置 KOTLINC" >&2
  exit 1
fi

for abi in $ABIS; do
  deps="$ROOT/build/android-deps/$abi/install"
  if [[ ! -f $deps/lib/libcurl.a ]]; then
    ANDROID_ABIS="$abi" "$ROOT/android/build-deps.sh"
  fi
  echo "构建 yuri-music ($abi)"
  cmake -S "$ROOT" -B "$ROOT/build/android-$abi" -G Ninja \
    -DCMAKE_TOOLCHAIN_FILE="$ROOT/cmake/android-toolchain.cmake" \
    -DANDROID_ABI="$abi" \
    -DANDROID_PLATFORM="android-$API_LEVEL" \
    -DCMAKE_BUILD_TYPE=Release >/dev/null
  cmake --build "$ROOT/build/android-$abi" --parallel "$JOBS" >/dev/null
done

rm -rf "$BUILD_DIR"
mkdir -p "$BUILD_DIR/assets" "$BUILD_DIR/lib"
cp -R "$ROOT/resources" "$BUILD_DIR/assets/resources"
cp "$ROOT/android/cacert.pem" "$BUILD_DIR/assets/resources/"

for abi in $ABIS; do
  mkdir -p "$BUILD_DIR/lib/$abi"
  for lib in libyuri_music.so libbass.so libbassflac.so; do
    src="$ROOT/build/android-$abi/$lib"
    if [[ ! -f $src ]]; then
      echo "缺少 Android 原生库 $src" >&2
      exit 1
    fi
    cp "$src" "$BUILD_DIR/lib/$abi/$lib"
  done
  "$LLVM_STRIP" --strip-unneeded "$BUILD_DIR/lib/$abi/libyuri_music.so"
done

# 编译 Pixel Journey 的 Activity 入口并生成 classes.dex
"$KOTLINC" "$ROOT/libs/pixel-journey/android/kotlin" -jvm-target 17 -cp "$PLATFORM_JAR" \
  -no-reflect -include-runtime -d "$BUILD_DIR/activity.jar"
"$BUILD_TOOLS/d8" --min-api "$API_LEVEL" --lib "$PLATFORM_JAR" --output "$BUILD_DIR" \
  "$BUILD_DIR/activity.jar"

"$AAPT2" compile --dir "$ROOT/android/res" -o "$BUILD_DIR/res.zip"
"$AAPT2" link \
  -I "$PLATFORM_JAR" \
  --manifest "$ROOT/android/AndroidManifest.xml" \
  -A "$BUILD_DIR/assets" \
  --min-sdk-version "$API_LEVEL" \
  --target-sdk-version "$API_LEVEL" \
  --version-code 1 \
  --version-name 1.0 \
  -o "$BUILD_DIR/base.apk" \
  "$BUILD_DIR/res.zip"

(
  cd "$BUILD_DIR"
  zip -q base.apk classes.dex
  zip -0 -q -r base.apk lib
)

"$ZIPALIGN" -P 16 -f 4 "$BUILD_DIR/base.apk" "$BUILD_DIR/aligned.apk"

KEYSTORE=${KEYSTORE:-$HOME/.android/debug.keystore}
if [[ ! -f $KEYSTORE ]]; then
  mkdir -p "$(dirname "$KEYSTORE")"
  keytool -genkeypair -keystore "$KEYSTORE" -alias androiddebugkey -storepass android \
    -keypass android -keyalg RSA -keysize 2048 -validity 10000 \
    -dname 'CN=Android Debug,O=Android,C=US'
fi

mkdir -p "$OUT_DIR"
APK="$OUT_DIR/yuri-music.apk"
"$APKSIGNER" sign --ks "$KEYSTORE" --ks-key-alias androiddebugkey --ks-pass pass:android \
  --key-pass pass:android --v4-signing-enabled false --out "$APK" "$BUILD_DIR/aligned.apk"
"$APKSIGNER" verify --verbose "$APK" >/dev/null
echo "APK: $APK"
