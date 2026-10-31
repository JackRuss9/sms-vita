#!/usr/bin/env bash
# Builds Super Mario Sunshine for the PS Vita: build/sms.vpk
#
# The first run downloads the PC port (sms-port/, at the version this project
# was made for, with its decompilation) and applies patches/sms-port/*.patch;
# when the patches change, sms-port/ is reset to that version and they are
# applied again.
#
#   ./build.sh            build (only what changed)
#   ./build.sh --clean    delete build/ first
#   JOBS=2 ./build.sh     fewer parallel compiler jobs
#   SMS_VITA_PROFILE=1 ./build.sh   the profiling build, in build-profile/
#                                   (build-profile/sms.vpk; slower, logs the
#                                   busiest functions)
#   SMS_VITA_O3=1 ./build.sh        everything compiled with -O3 (the normal
#                                   build uses -O2), in build-o3/
#   SMS_VITA_LTO=1 ./build.sh       link-time optimisation for the graphics
#                                   layer, in build-lto/
#   SMS_VITA_LTO=2 ./build.sh       link-time optimisation for everything, in
#                                   build-lto-all/ (save states then load the
#                                   position only)
set -euo pipefail
cd "$(dirname "$0")"

SMS_PORT_URL=https://github.com/chasem-dev/sms-pc-port.git
SMS_PORT_COMMIT=fb2a93ba014cd5888c85c00a5e32412328d81fa0
JOBS=${JOBS:-$(nproc)}
O3=OFF
LTO=OFF
if [[ "${SMS_VITA_LTO:-0}" == "1" ]]; then
  B=build-lto
  PROFILE=OFF
  LTO=GX
elif [[ "${SMS_VITA_LTO:-0}" == "2" ]]; then
  B=build-lto-all
  PROFILE=OFF
  LTO=ALL
elif [[ "${SMS_VITA_PROFILE:-0}" == "1" ]]; then
  B=build-profile
  PROFILE=ON
elif [[ "${SMS_VITA_O3:-0}" == "1" ]]; then
  B=build-o3
  PROFILE=OFF
  O3=ON
else
  B=build
  PROFILE=OFF
fi

[[ -n "${VITASDK:-}" ]] || { echo "ERROR: VITASDK is not set."; exit 1; }
for tool in git cmake python3 patch make; do
  command -v "$tool" >/dev/null || { echo "ERROR: $tool is not installed (sudo apt install $tool)."; exit 1; }
done

if [[ "${1:-}" == "--clean" ]]; then
  rm -rf "$B"
fi

if [[ ! -d sms-port/.git ]]; then
  echo "== Downloading the PC port (sms-port) and its decompilation"
  git clone "$SMS_PORT_URL" sms-port
  git -C sms-port checkout -q "$SMS_PORT_COMMIT"
  git -C sms-port submodule update --init --recursive
fi

# The patches, applied to a clean sms-port whenever they change.
want=$(cat patches/sms-port/*.patch | sha256sum | cut -d' ' -f1)
have=$(cat sms-port/.sms-vita-patches 2>/dev/null || true)
if [[ "$want" != "$have" ]]; then
  echo "== Applying patches/sms-port to a clean sms-port"
  git -C sms-port reset -q --hard "$SMS_PORT_COMMIT"
  git -C sms-port clean -q -fd
  for p in patches/sms-port/*.patch; do
    echo "   $p"
    git -C sms-port apply "../$p"
  done
  echo "$want" > sms-port/.sms-vita-patches
fi

# vitaGL and the libraries it needs (built once, into deps/prefix)
bash vita/deps.sh

mkdir -p "$B"
pad=$(cat "$B/text_pad" 2>/dev/null || echo 0)
for attempt in 1 2 3; do
  echo "== Configuring (code segment padding: $pad bytes)"
  cmake -S . -B "$B" -DCMAKE_TOOLCHAIN_FILE="$VITASDK/share/vita.toolchain.cmake" \
    -DCMAKE_BUILD_TYPE=RelWithDebInfo -DSMS_VITA_TEXT_PAD="$pad" -DSMS_VITA_PROFILE="$PROFILE" -DSMS_VITA_O3="$O3" -DSMS_VITA_LTO="$LTO" \
    -DSMS_VITA_COMMIT="$(git rev-parse --short HEAD 2>/dev/null || echo unknown)"
  echo "== Building with $JOBS jobs"
  set +e
  cmake --build "$B" -j "$JOBS" 2>&1 | tee "$B/last-build.log"
  status=${PIPESTATUS[0]}
  set -e
  if [[ $status -eq 0 ]]; then
    break
  fi
  if ! grep -q 'for SCE data at end of segment 0' "$B/last-build.log"; then
    echo "ERROR: the build failed (see above)."
    exit 1
  fi
  # vita-elf-create wants room at the end of the code segment: pad it past
  # the 64 KiB boundary where the data segment starts (vita/src/text_pad.c).
  gap=$("$VITASDK/bin/arm-vita-eabi-readelf" -l -W "$B/sms" | python3 -c '
import sys
loads = [l.split() for l in sys.stdin if l.split()[:1] == ["LOAD"]]
end0 = int(loads[0][2], 16) + int(loads[0][5], 16)
print(int(loads[1][2], 16) - end0)')
  pad=$((pad + gap + 256))
  echo "$pad" > "$B/text_pad"
  echo "== The code segment ends $gap bytes before the data segment; padding it by $pad bytes and linking again"
done
[[ $status -eq 0 ]] || { echo "ERROR: still no room for the Vita's module information."; exit 1; }
echo
ls -la "$B/sms.vpk"
echo "SUCCESS: $B/sms.vpk"
