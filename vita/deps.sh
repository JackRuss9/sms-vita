#!/usr/bin/env bash
# Builds the Vita graphics libraries the game links (called by build.sh):
# vitaGL (OpenGL on the Vita's GPU) and what it needs: vitaShaRK (the shader
# compiler, which uses the system's libshacccg.suprx at run time),
# SceShaccCgExt and math-neon. Each is downloaded at a fixed version into
# deps/src and built into deps/prefix (lib/, include/); nothing is installed
# into VitaSDK. A library is rebuilt only when its version or flags change.
set -euo pipefail
cd "$(dirname "$0")/.."

D=$PWD/deps
P=$D/prefix
JOBS=${JOBS:-$(nproc)}
mkdir -p "$D/src" "$P/lib" "$P/include"

# name url commit
fetch() {
  local name=$1 url=$2 commit=$3 dir=$D/src/$1
  if [[ ! -d $dir/.git ]]; then
    echo "== Downloading $name"
    git clone -q "$url" "$dir"
  fi
  if [[ "$(git -C "$dir" rev-parse HEAD)" != "$commit" ]]; then
    git -C "$dir" fetch -q origin "$commit" 2>/dev/null || git -C "$dir" fetch -q origin
    git -C "$dir" checkout -q --force "$commit"
    git -C "$dir" clean -q -fdx
  fi
}

# up_to_date name stamp: true when deps/prefix has the build of this stamp
up_to_date() { [[ "$(cat "$P/.$1" 2>/dev/null || true)" == "$2" ]]; }
done_build() { echo "$2" > "$P/.$1"; }

CC="arm-vita-eabi-gcc -I$P/include"
CXX="arm-vita-eabi-g++ -I$P/include"
AR=arm-vita-eabi-gcc-ar

# SceShaccCgExt: extensions to the system shader compiler (vitaShaRK uses them)
fetch SceShaccCgExt https://github.com/bythos14/SceShaccCgExt.git 102192366c25fe7b8fec073d665494b6172605c3
stamp=102192366c25fe7b8fec073d665494b6172605c3
if ! up_to_date SceShaccCgExt "$stamp"; then
  echo "== Building SceShaccCgExt"
  rm -rf "$D/src/SceShaccCgExt/build"
  cmake -S "$D/src/SceShaccCgExt" -B "$D/src/SceShaccCgExt/build" -DCMAKE_POLICY_VERSION_MINIMUM=3.5 \
    -DCMAKE_TOOLCHAIN_FILE="$VITASDK/share/vita.toolchain.cmake" -DCMAKE_INSTALL_PREFIX="$P" \
    -DCMAKE_C_FLAGS="-std=gnu11 -Wno-error=implicit-function-declaration -Wno-error=int-conversion -Wno-error=incompatible-pointer-types" \
    -DCMAKE_CXX_FLAGS="-std=gnu++11 -Wno-error=implicit-function-declaration -Wno-error=int-conversion -Wno-error=incompatible-pointer-types" >/dev/null
  cmake --build "$D/src/SceShaccCgExt/build" -j "$JOBS" >/dev/null
  cmake --install "$D/src/SceShaccCgExt/build" >/dev/null
  done_build SceShaccCgExt "$stamp"
fi

# math-neon: fast maths vitaGL uses
fetch math-neon https://github.com/Rinnegatamante/math-neon.git 0faab814782c071ff4015527f1ca955ab1ccc470
stamp=0faab814782c071ff4015527f1ca955ab1ccc470
if ! up_to_date math-neon "$stamp"; then
  echo "== Building math-neon"
  make -C "$D/src/math-neon" -j "$JOBS" CC="$CC" AR="$AR" >/dev/null
  cp "$D/src/math-neon/libmathneon.a" "$P/lib/"
  cp "$D/src/math-neon/source/math_neon.h" "$P/include/"
  done_build math-neon "$stamp"
fi

# vitaShaRK: compiles shaders at run time with the system's compiler
fetch vitaShaRK https://github.com/Rinnegatamante/vitaShaRK.git df24065e65098b2d1ac533760109ad4367573f28
stamp=df24065e65098b2d1ac533760109ad4367573f28
if ! up_to_date vitaShaRK "$stamp"; then
  echo "== Building vitaShaRK"
  make -C "$D/src/vitaShaRK" -j "$JOBS" CC="$CC" AR="$AR" >/dev/null
  cp "$D/src/vitaShaRK/libvitashark.a" "$P/lib/"
  cp "$D/src/vitaShaRK/source/vitashark.h" "$P/include/"
  done_build vitaShaRK "$stamp"
fi

# vitaGL. Options (its Makefile):
#   HAVE_SHARK_LOG      shader compiler messages (glGetShaderInfoLog)
#   HAVE_SHADER_CACHE   compiled shaders kept on the memory card, so a shader
#                       is compiled once (ux0:data/sms/shader_cache)
#   STORE_DEPTH_STENCIL depth buffers kept between scenes: the GameCube's EFB
#                       keeps its depth across copies, which end a scene here
#   HAVE_VERTEX_LAYOUT_CACHE  a draw with the program and vertex layout of a
#                       recent one reuses its patched vertex program instead
#                       of hashing its attributes again (32 entries:
#                       vita/vitagl-patches/0004)
#   VGL_LOG=1 ./build.sh   also logs vitaGL's errors to ux0:data/vitaGL.log
VGL_COMMIT=7635e3ceb3c52e34ca2e51d2281628d6c756a35b
VGL_FLAGS="HAVE_SHARK_LOG=1 HAVE_SHADER_CACHE=1 STORE_DEPTH_STENCIL=1 HAVE_VERTEX_LAYOUT_CACHE=1"
if [[ "${VGL_LOG:-0}" == "1" ]]; then
  VGL_FLAGS="$VGL_FLAGS LOG_ERRORS=2"
else
  VGL_FLAGS="$VGL_FLAGS NO_DEBUG=1"
fi
fetch vitaGL https://github.com/Rinnegatamante/vitaGL.git "$VGL_COMMIT"
patches=$(cat vita/vitagl-patches/*.patch 2>/dev/null | sha256sum | cut -d' ' -f1)
stamp="$VGL_COMMIT $VGL_FLAGS $patches"
if ! up_to_date vitaGL "$stamp"; then
  echo "== Building vitaGL ($VGL_FLAGS)"
  git -C "$D/src/vitaGL" checkout -q --force "$VGL_COMMIT"
  git -C "$D/src/vitaGL" clean -q -fdx
  for p in vita/vitagl-patches/*.patch; do
    [[ -e $p ]] || continue
    git -C "$D/src/vitaGL" apply "$PWD/$p"
  done
  # shellcheck disable=SC2086
  make -C "$D/src/vitaGL" -j "$JOBS" CC="$CC" CXX="$CXX" AR="$AR" $VGL_FLAGS >/dev/null
  cp "$D/src/vitaGL/libvitaGL.a" "$P/lib/"
  cp "$D/src/vitaGL/source/vitaGL.h" "$P/include/"
  done_build vitaGL "$stamp"
fi
echo "== Graphics libraries ready (deps/prefix)"
