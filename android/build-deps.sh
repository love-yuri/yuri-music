#!/usr/bin/env bash
# 构建 Android 交叉编译所需的第三方静态库，安装到 build/android-deps/<abi>/install。
set -euo pipefail

ROOT=$(cd "$(dirname "$0")/.." && pwd)
BUILD_ROOT=${YURI_ANDROID_DEPS_ROOT:-$ROOT/build/android-deps}
ABIS=${ANDROID_ABIS:-arm64-v8a}
API_LEVEL=${ANDROID_PLATFORM_LEVEL:-34}
JOBS=${JOBS:-$(nproc)}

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
TOOLCHAIN="$NDK/build/cmake/android.toolchain.cmake"
HOST_TAG="linux-x86_64"
PREBUILT="$NDK/toolchains/llvm/prebuilt/$HOST_TAG"
SYSROOT="$PREBUILT/sysroot"
DOWNLOADS="$BUILD_ROOT/downloads"
SRC="$BUILD_ROOT/src"
mkdir -p "$DOWNLOADS" "$SRC"

fetch() {
  local name=$1 url=$2 archive=$3
  if [[ ! -f $DOWNLOADS/$archive ]]; then
    echo "下载 $name"
    curl -fL --retry 3 --connect-timeout 20 -o "$DOWNLOADS/$archive.part" "$url"
    mv "$DOWNLOADS/$archive.part" "$DOWNLOADS/$archive"
  fi
}

extract() {
  local name=$1 archive=$2
  local dir="$SRC/$name"
  if [[ ! -d $dir ]]; then
    mkdir -p "$dir"
    tar -xf "$DOWNLOADS/$archive" -C "$dir" --strip-components=1
  fi
}

ZLIB_VERSION=1.3.1
FREETYPE_VERSION=2.13.3
LIBPNG_VERSION=1.6.47
JPEG_VERSION=3.1.0
EXPAT_VERSION=2.7.1
OPENSSL_VERSION=3.4.1
CURL_VERSION=8.11.1
GLAZE_VERSION=9.1.0
VULKAN_HEADERS_VERSION=1.4.363

fetch zlib "https://github.com/madler/zlib/releases/download/v$ZLIB_VERSION/zlib-$ZLIB_VERSION.tar.gz" "zlib-$ZLIB_VERSION.tar.gz"
fetch freetype "https://github.com/freetype/freetype/archive/refs/tags/VER-2-13-3.tar.gz" "freetype-$FREETYPE_VERSION.tar.gz"
fetch libpng "https://github.com/pnggroup/libpng/archive/refs/tags/v$LIBPNG_VERSION.tar.gz" "libpng-$LIBPNG_VERSION.tar.gz"
fetch libjpeg-turbo "https://github.com/libjpeg-turbo/libjpeg-turbo/archive/refs/tags/$JPEG_VERSION.tar.gz" "libjpeg-turbo-$JPEG_VERSION.tar.gz"
fetch expat "https://github.com/libexpat/libexpat/archive/refs/tags/R_${EXPAT_VERSION//./_}.tar.gz" "expat-$EXPAT_VERSION.tar.gz"
fetch openssl "https://github.com/openssl/openssl/releases/download/openssl-$OPENSSL_VERSION/openssl-$OPENSSL_VERSION.tar.gz" "openssl-$OPENSSL_VERSION.tar.gz"
fetch curl "https://github.com/curl/curl/releases/download/curl-${CURL_VERSION//./_}/curl-$CURL_VERSION.tar.xz" "curl-$CURL_VERSION.tar.xz"
fetch glaze "https://github.com/stephenberry/glaze/archive/refs/tags/v$GLAZE_VERSION.tar.gz" "glaze-$GLAZE_VERSION.tar.gz"
fetch vulkan-headers "https://github.com/KhronosGroup/Vulkan-Headers/archive/refs/tags/v$VULKAN_HEADERS_VERSION.tar.gz" "vulkan-headers-$VULKAN_HEADERS_VERSION.tar.gz"
fetch bass "https://www.un4seen.com/files/bass24-android.zip" "bass24-android.zip"
fetch bassflac "https://www.un4seen.com/files/bassflac24-android.zip" "bassflac24-android.zip"

extract zlib "zlib-$ZLIB_VERSION.tar.gz"
extract freetype "freetype-$FREETYPE_VERSION.tar.gz"
extract libpng "libpng-$LIBPNG_VERSION.tar.gz"
extract libjpeg-turbo "libjpeg-turbo-$JPEG_VERSION.tar.gz"
extract expat "expat-$EXPAT_VERSION.tar.gz"
extract openssl "openssl-$OPENSSL_VERSION.tar.gz"
extract curl "curl-$CURL_VERSION.tar.xz"
extract glaze "glaze-$GLAZE_VERSION.tar.gz"
extract vulkan-headers "vulkan-headers-$VULKAN_HEADERS_VERSION.tar.gz"

cmake_build() {
  local name=$1 source=$2 build=$3 prefix=$4
  shift 4
  if [[ -f $prefix/.stamp-$name ]]; then
    return
  fi
  echo "构建 $name ($ABI)"
  rm -rf "$build"
  cmake -S "$source" -B "$build" -G Ninja \
    -DCMAKE_TOOLCHAIN_FILE="$TOOLCHAIN" \
    -DANDROID_ABI="$ABI" \
    -DANDROID_PLATFORM="android-$API_LEVEL" \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_INSTALL_PREFIX="$prefix" \
    -DCMAKE_POSITION_INDEPENDENT_CODE=ON \
    -DBUILD_SHARED_LIBS=OFF "$@"
  cmake --build "$build" --parallel "$JOBS"
  cmake --install "$build" >/dev/null
  touch "$prefix/.stamp-$name"
}

install_headers_package() {
  local prefix=$1
  mkdir -p "$prefix/include" "$prefix/lib/cmake/glaze"
  rm -rf "$prefix/include/glaze"
  cp -r "$SRC/glaze/include/glaze" "$prefix/include/glaze"
  cat > "$prefix/lib/cmake/glaze/glazeConfig.cmake" <<'EOF'
add_library(glaze::glaze INTERFACE IMPORTED)
set_target_properties(glaze::glaze PROPERTIES
  INTERFACE_INCLUDE_DIRECTORIES "${CMAKE_CURRENT_LIST_DIR}/../../../include"
  INTERFACE_COMPILE_FEATURES "cxx_std_23"
  INTERFACE_COMPILE_OPTIONS "-Wno-missing-braces")
EOF
  touch "$prefix/.stamp-glaze"

  if [[ ! -f $prefix/.stamp-vulkan-headers ]]; then
    mkdir -p "$prefix/include"
    rm -rf "$prefix/include/vulkan"
    cp -r "$SRC/vulkan-headers/include/vulkan" "$prefix/include/vulkan"
    touch "$prefix/.stamp-vulkan-headers"
  fi
}

install_bass() {
  local abi_dir="$ROOT/libs/bass24/android"
  mkdir -p "$abi_dir"
  local tmp="$BUILD_ROOT/bass-unpack"
  rm -rf "$tmp"
  mkdir -p "$tmp"
  unzip -q -o "$DOWNLOADS/bass24-android.zip" 'libs/*' -d "$tmp/bass"
  unzip -q -o "$DOWNLOADS/bassflac24-android.zip" 'libs/*' -d "$tmp/bassflac"
  for abi in arm64-v8a armeabi-v7a x86 x86_64; do
    if [[ -f $tmp/bass/libs/$abi/libbass.so ]]; then
      mkdir -p "$abi_dir/$abi"
      cp "$tmp/bass/libs/$abi/libbass.so" "$abi_dir/$abi/"
      cp "$tmp/bassflac/libs/$abi/libbassflac.so" "$abi_dir/$abi/"
    fi
  done
}

install_bass

for ABI in $ABIS; do
  PREFIX="$BUILD_ROOT/$ABI/install"
  mkdir -p "$PREFIX"
  case "$ABI" in
    arm64-v8a) TRIPLE=aarch64-linux-android; OPENSSL_TARGET=android-arm64 ;;
    x86_64) TRIPLE=x86_64-linux-android; OPENSSL_TARGET=android-x86_64 ;;
    *) echo "不支持的 ABI: $ABI" >&2; exit 1 ;;
  esac

  if [[ ! -f $PREFIX/.stamp-zlib ]]; then
    cmake_build zlib "$SRC/zlib" "$BUILD_ROOT/zlib-$ABI" "$PREFIX" \
      -DZLIB_BUILD_EXAMPLES=OFF -DZLIB_BUILD_TESTING=OFF
  fi

  if [[ ! -f $PREFIX/.stamp-freetype ]]; then
    cmake_build freetype "$SRC/freetype" "$BUILD_ROOT/freetype-$ABI" "$PREFIX" \
      -DFT_DISABLE_ZLIB=ON -DFT_DISABLE_BZIP2=ON -DFT_DISABLE_PNG=ON \
      -DFT_DISABLE_HARFBUZZ=ON -DFT_DISABLE_BROTLI=ON
  fi

  if [[ ! -f $PREFIX/.stamp-libpng ]]; then
    cmake_build libpng "$SRC/libpng" "$BUILD_ROOT/libpng-$ABI" "$PREFIX" \
      -DPNG_SHARED=OFF -DPNG_STATIC=ON -DPNG_TESTS=OFF -DPNG_TOOLS=OFF \
      -DPNG_FRAMEWORK=OFF -DZLIB_INCLUDE_DIR="$PREFIX/include" \
      -DZLIB_LIBRARY="$PREFIX/lib/libz.a"
  fi

  if [[ ! -f $PREFIX/.stamp-libjpeg-turbo ]]; then
    cmake_build libjpeg-turbo "$SRC/libjpeg-turbo" "$BUILD_ROOT/libjpeg-turbo-$ABI" "$PREFIX" \
      -DENABLE_SHARED=OFF -DENABLE_STATIC=ON -DWITH_SIMD=OFF -DWITH_TURBOJPEG=OFF \
      -DWITH_TOOLS=OFF -DWITH_TESTS=OFF
  fi

  if [[ ! -f $PREFIX/.stamp-expat ]]; then
    cmake_build expat "$SRC/expat/expat" "$BUILD_ROOT/expat-$ABI" "$PREFIX" \
      -DEXPAT_SHARED_LIBS=OFF -DEXPAT_BUILD_TOOLS=OFF -DEXPAT_BUILD_TESTS=OFF \
      -DEXPAT_BUILD_EXAMPLES=OFF -DEXPAT_BUILD_DOCS=OFF -DEXPAT_BUILD_PKGCONFIG=OFF
  fi

  if [[ ! -f $PREFIX/.stamp-openssl ]]; then
    echo "构建 openssl ($ABI)"
    export PATH="$PREBUILT/bin:$PATH"
    export ANDROID_NDK_ROOT="$NDK"
    export ANDROID_NDK_HOME="$NDK"
    (
      cd "$SRC/openssl"
      make clean >/dev/null 2>&1 || true
      ./Configure "$OPENSSL_TARGET" -D__ANDROID_API__="$API_LEVEL" \
        --prefix="$PREFIX" --openssldir="$PREFIX/ssl" \
        no-shared no-tests no-docs no-apps -fPIC \
        CC="$TRIPLE$API_LEVEL-clang" AR=llvm-ar RANLIB=llvm-ranlib >/dev/null
      make -j"$JOBS" build_libs >/dev/null
      make install_sw >/dev/null
    )
    touch "$PREFIX/.stamp-openssl"
  fi

  if [[ ! -f $PREFIX/.stamp-curl ]]; then
    cmake_build curl "$SRC/curl" "$BUILD_ROOT/curl-$ABI" "$PREFIX" \
      -DBUILD_CURL_EXE=OFF -DBUILD_TESTING=OFF \
      -DCURL_USE_OPENSSL=ON -DOPENSSL_ROOT_DIR="$PREFIX" -DOPENSSL_USE_STATIC_LIBS=ON \
      -DOPENSSL_INCLUDE_DIR="$PREFIX/include" -DOPENSSL_SSL_LIBRARY="$PREFIX/lib/libssl.a" \
      -DOPENSSL_CRYPTO_LIBRARY="$PREFIX/lib/libcrypto.a" \
      -DCURL_ZLIB=ON -DZLIB_INCLUDE_DIR="$PREFIX/include" -DZLIB_LIBRARY="$PREFIX/lib/libz.a" \
      -DCURL_USE_LIBPSL=OFF -DCURL_BROTLI=OFF -DCURL_ZSTD=OFF -DUSE_LIBIDN2=OFF \
      -DCURL_USE_LIBSSH2=OFF -DUSE_NGHTTP2=OFF \
      -DCURL_DISABLE_BEARER_AUTH=ON -DCURL_DISABLE_DIGEST_AUTH=ON \
      -DCURL_DISABLE_DOH=ON -DCURL_DISABLE_ECH=ON -DCURL_DISABLE_FTP=ON \
      -DCURL_DISABLE_GOPHER=ON -DCURL_DISABLE_IMAP=ON -DCURL_DISABLE_LDAP=ON \
      -DCURL_DISABLE_LDAPS=ON -DCURL_DISABLE_MQTT=ON -DCURL_DISABLE_POP3=ON \
      -DCURL_DISABLE_RTSP=ON -DCURL_DISABLE_SMB=ON -DCURL_DISABLE_SMTP=ON \
      -DCURL_DISABLE_TELNET=ON -DCURL_DISABLE_TFTP=ON -DCURL_DISABLE_FILE=ON \
      -DCURL_DISABLE_PROXY=ON -DCURL_DISABLE_NETRC=ON -DCURL_DISABLE_ALTSVC=ON \
      -DCURL_DISABLE_HSTS=ON -DCURL_DISABLE_WEBSOCKETS=ON
  fi

  install_headers_package "$PREFIX"
  echo "完成 $ABI -> $PREFIX"
done
