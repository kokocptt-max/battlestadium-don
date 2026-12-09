#!/usr/bin/env bash
# Builds, for Android arm64-v8a (API 26), the third-party libraries that PCSX2's CMake requires
# (cmake/SearchForStuff.cmake) and that neither the NDK nor the earlier CI steps provide:
# SDL3, FreeType, plutovg, plutosvg, rapidyaml, libcurl, libpcap and shaderc. libpng, libjpeg-turbo, Zstd,
# LZ4 and libwebp are built by their own steps in .github/workflows/android-runtime-arm64.yml.
#
# Everything is static and installed under <prefix>, which the workflow passes to PCSX2's configure
# step through CMAKE_FIND_ROOT_PATH. Versions are the ones of the desktop container
# (tools/container/build-deps.sh) where one exists there.
#
# Reduced builds, on purpose: libcurl has no TLS backend and libpcap has no capture-device
# extras. The GS bridge never makes a network request or opens a capture device; these libraries
# are linked only because PCSX2's `common` and `PCSX2` targets reference them. Anything that needs
# HTTPS or DEV9 networking is out of the Android scope of this repository.
#
# Usage: bash tools/android/build_pcsx2_deps.sh <install prefix> <work directory>
# Needs: ANDROID_HOME (NDK 27.2.12479018 installed; DON_ANDROID_NDK overrides the path), git, curl, cmake,
# ninja, sha256sum.
set -euo pipefail

PREFIX="${1:?usage: build_pcsx2_deps.sh <install prefix> <work directory>}"
WORK="${2:?usage: build_pcsx2_deps.sh <install prefix> <work directory>}"
# The NDK is the pinned one used by every other Android step of the workflow. ANDROID_NDK_ROOT is not
# used: on hosted runners it points at the preinstalled NDK, which is a different release.
NDK="${DON_ANDROID_NDK:-${ANDROID_HOME:?ANDROID_HOME must be set}/ndk/27.2.12479018}"
JOBS="$(nproc)"

SDL_TAG=release-3.4.12            # SDL 3.4.12 (container: SDL3-3.4.12)
FREETYPE_TAG=VER-2-13-3           # PCSX2 needs >= 2.10 (COLRv0)
PLUTOVG_TAG=v1.3.2
PLUTOSVG_TAG=v0.0.7
RAPIDYAML=0.12.1
RAPIDYAML_SHA256=e9efcdd17f86287748793cf21d106e461fcad8d103a3e5a23632afe93828660d
CURL_TAG=curl-8_11_1
LIBPCAP_TAG=libpcap-1.10.5
# shaderc 2026.2 with the exact third-party commits PCSX2 v2.8.2 pins (tools/container/build-deps.sh).
SHADERC=2026.2
SHADERC_SHA256=f924178e75e3293082481b25ed64d5e48a795b479dac3bd3c83d23070855df42
SHADERC_GLSLANG=275822a6261ee689aadb1da5f09a0ec2f058685c
SHADERC_GLSLANG_SHA256=971848a1cc639ce8dc244e778b17efe0f690e32ac398a75e31d1c67ad06d3e0a
SHADERC_SPIRVHEADERS=58006c901d1d5c37dece6b6610e9af87fa951375
SHADERC_SPIRVHEADERS_SHA256=a6cb1b300bb8171795e116457e858e555334749f9cacaed8068ae0ef8681110c
SHADERC_SPIRVTOOLS=6337eb62cadd7d124ac6789bf39c0f71148f0a73
SHADERC_SPIRVTOOLS_SHA256=e156be0bd81c8812f1bff8e520422bfa9df61b3045587b9eb483185f1074a7b2
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
SHADERC_PATCH="$ROOT/third_party/pcsx2/.github/workflows/scripts/common/shaderc-changes.patch"

test -f "$NDK/build/cmake/android.toolchain.cmake" || { echo "error: NDK not found at $NDK" >&2; exit 1; }
mkdir -p "$PREFIX" "$WORK"

# build <name> <source dir> [cmake args...]
build() {
  local name=$1 src=$2
  shift 2
  echo "::group::$name"
  cmake -S "$src" -B "$WORK/$name-build" -G Ninja \
    -DCMAKE_TOOLCHAIN_FILE="$NDK/build/cmake/android.toolchain.cmake" \
    -DANDROID_ABI=arm64-v8a \
    -DANDROID_PLATFORM=android-26 \
    -DANDROID_STL=c++_shared \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_INSTALL_PREFIX="$PREFIX" \
    -DCMAKE_PREFIX_PATH="$PREFIX" \
    -DCMAKE_FIND_ROOT_PATH="$PREFIX" \
    -DCMAKE_POSITION_INDEPENDENT_CODE=ON \
    "$@"
  cmake --build "$WORK/$name-build" --parallel "$JOBS"
  cmake --install "$WORK/$name-build"
  echo "::endgroup::"
}

# fetch_tag <name> <url> <tag>: shallow clone of one tag
fetch_tag() {
  git clone --quiet --depth 1 --branch "$3" "$2" "$WORK/$1"
}

need() { # <file>...: every file must exist and not be empty
  local f
  for f in "$@"; do
    test -s "$f" || { echo "error: expected build output is missing: $f" >&2; exit 1; }
  done
}

fetch_tag SDL https://github.com/libsdl-org/SDL.git "$SDL_TAG"
build SDL3 "$WORK/SDL" \
  -DSDL_SHARED=OFF -DSDL_STATIC=ON \
  -DSDL_TESTS=OFF -DSDL_TEST_LIBRARY=OFF -DSDL_EXAMPLES=OFF \
  -DSDL_DIALOG=OFF -DSDL_TRAY=OFF
need "$PREFIX/lib/libSDL3.a" "$PREFIX/include/SDL3/SDL.h"

fetch_tag freetype https://github.com/freetype/freetype.git "$FREETYPE_TAG"
build freetype "$WORK/freetype" \
  -DBUILD_SHARED_LIBS=OFF \
  -DFT_DISABLE_BZIP2=ON -DFT_DISABLE_PNG=ON -DFT_DISABLE_HARFBUZZ=ON -DFT_DISABLE_BROTLI=ON
need "$PREFIX/lib/libfreetype.a" "$PREFIX/include/freetype2/ft2build.h"

fetch_tag plutovg https://github.com/sammycage/plutovg.git "$PLUTOVG_TAG"
build plutovg "$WORK/plutovg" \
  -DBUILD_SHARED_LIBS=OFF -DPLUTOVG_BUILD_EXAMPLES=OFF
need "$PREFIX/lib/libplutovg.a"

fetch_tag plutosvg https://github.com/sammycage/plutosvg.git "$PLUTOSVG_TAG"
build plutosvg "$WORK/plutosvg" \
  -DBUILD_SHARED_LIBS=OFF -DPLUTOSVG_ENABLE_FREETYPE=OFF -DPLUTOSVG_BUILD_EXAMPLES=OFF
need "$PREFIX/lib/libplutosvg.a"

# rapidyaml: the release tarball already contains its submodules (c4core, ...).
curl -fsSL --retry 5 --retry-delay 5 -o "$WORK/ryml.tgz" \
  "https://github.com/biojppm/rapidyaml/releases/download/v$RAPIDYAML/rapidyaml-$RAPIDYAML-src.tgz"
echo "$RAPIDYAML_SHA256  $WORK/ryml.tgz" | sha256sum --check --strict -
tar -C "$WORK" -xf "$WORK/ryml.tgz"
build rapidyaml "$WORK/rapidyaml-$RAPIDYAML-src" \
  -DBUILD_SHARED_LIBS=OFF -DRYML_BUILD_TESTS=OFF -DRYML_BUILD_TOOLS=OFF -DRYML_BUILD_API=OFF
need "$PREFIX/lib/libryml.a"

fetch_tag curl https://github.com/curl/curl.git "$CURL_TAG"
build curl "$WORK/curl" \
  -DBUILD_SHARED_LIBS=OFF -DBUILD_STATIC_LIBS=ON -DBUILD_CURL_EXE=OFF -DBUILD_TESTING=OFF \
  -DCURL_ENABLE_SSL=OFF -DCURL_USE_LIBPSL=OFF -DUSE_LIBIDN2=OFF -DUSE_NGHTTP2=OFF \
  -DCURL_USE_LIBSSH2=OFF -DCURL_DISABLE_LDAP=ON -DHTTP_ONLY=ON
need "$PREFIX/lib/libcurl.a" "$PREFIX/include/curl/curl.h"

fetch_tag libpcap https://github.com/the-tcpdump-group/libpcap.git "$LIBPCAP_TAG"
build libpcap "$WORK/libpcap" \
  -DBUILD_SHARED_LIBS=OFF -DBUILD_WITH_LIBNL=OFF \
  -DDISABLE_DBUS=ON -DDISABLE_BLUETOOTH=ON -DDISABLE_RDMA=ON -DDISABLE_DPDK=ON \
  -DDISABLE_NETMAP=ON -DDISABLE_USB=ON -DENABLE_REMOTE=OFF
need "$PREFIX/lib/libpcap.a" "$PREFIX/include/pcap.h"

# Shaderc. The NDK only carries shaderc *sources* for ndk-build (no prebuilt library), so it is built
# from the release PCSX2 pins. PCSX2's own patch (from its tree, fetched by tools/setup/fetch_pcsx2.sh)
# keeps only the shared library; it does not change the API. The result is libshaderc_shared.so, which
# the GS library will need next to it at run time.
test -f "$SHADERC_PATCH" || { echo "error: $SHADERC_PATCH is missing; run tools/setup/fetch_pcsx2.sh first" >&2; exit 1; }
fetch_tarball() { # <sha256> <file> <url>
  curl -fsSL --retry 5 --retry-delay 5 -o "$WORK/$2" "$3"
  echo "$1  $WORK/$2" | sha256sum --check --strict -
}
fetch_tarball "$SHADERC_SHA256" shaderc.tar.gz \
  "https://github.com/google/shaderc/archive/v$SHADERC/shaderc-$SHADERC.tar.gz"
fetch_tarball "$SHADERC_GLSLANG_SHA256" glslang.tar.gz \
  "https://github.com/KhronosGroup/glslang/archive/$SHADERC_GLSLANG/shaderc-glslang-$SHADERC_GLSLANG.tar.gz"
fetch_tarball "$SHADERC_SPIRVHEADERS_SHA256" spirv-headers.tar.gz \
  "https://github.com/KhronosGroup/SPIRV-Headers/archive/$SHADERC_SPIRVHEADERS/shaderc-spirv-headers-$SHADERC_SPIRVHEADERS.tar.gz"
fetch_tarball "$SHADERC_SPIRVTOOLS_SHA256" spirv-tools.tar.gz \
  "https://github.com/KhronosGroup/SPIRV-Tools/archive/$SHADERC_SPIRVTOOLS/shaderc-spirv-tools-$SHADERC_SPIRVTOOLS.tar.gz"
tar -C "$WORK" -xf "$WORK/shaderc.tar.gz"
SHADERC_SRC="$WORK/shaderc-$SHADERC"
tar -C "$SHADERC_SRC/third_party" -xf "$WORK/glslang.tar.gz"
mv "$SHADERC_SRC/third_party/glslang-$SHADERC_GLSLANG" "$SHADERC_SRC/third_party/glslang"
tar -C "$SHADERC_SRC/third_party" -xf "$WORK/spirv-headers.tar.gz"
mv "$SHADERC_SRC/third_party/SPIRV-Headers-$SHADERC_SPIRVHEADERS" "$SHADERC_SRC/third_party/spirv-headers"
tar -C "$SHADERC_SRC/third_party" -xf "$WORK/spirv-tools.tar.gz"
mv "$SHADERC_SRC/third_party/SPIRV-Tools-$SHADERC_SPIRVTOOLS" "$SHADERC_SRC/third_party/spirv-tools"
(cd "$SHADERC_SRC" && patch -p1 < "$SHADERC_PATCH")
build shaderc "$SHADERC_SRC" \
  -DSHADERC_SKIP_TESTS=ON -DSHADERC_SKIP_EXAMPLES=ON -DSHADERC_SKIP_COPYRIGHT_CHECK=ON \
  -DSPIRV_SKIP_EXECUTABLES=ON -DSPIRV_SKIP_TESTS=ON -DENABLE_GLSLANG_BINARIES=OFF
need "$PREFIX/lib/libshaderc_shared.so" "$PREFIX/include/shaderc/shaderc.h"

echo "Android PCSX2 dependencies installed under $PREFIX"
