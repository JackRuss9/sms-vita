#!/usr/bin/env bash
# Builds Super Mario Sunshine for the PS Vita: build/sms.vpk
#
# The first run downloads the PC port (sms-port/, at the version this project
# was made for, with its decompilation) and applies patches/sms-port/*.patch.
#
#   ./build.sh            build (only what changed)
#   ./build.sh --clean    delete build/ first
#   JOBS=2 ./build.sh     fewer parallel compiler jobs
set -euo pipefail
cd "$(dirname "$0")"

SMS_PORT_URL=https://github.com/chasem-dev/sms-pc-port.git
SMS_PORT_COMMIT=fb2a93ba014cd5888c85c00a5e32412328d81fa0
JOBS=${JOBS:-$(nproc)}

[[ -n "${VITASDK:-}" ]] || { echo "ERROR: VITASDK is not set."; exit 1; }
for tool in git cmake python3 patch; do
  command -v "$tool" >/dev/null || { echo "ERROR: $tool is not installed (sudo apt install $tool)."; exit 1; }
done

if [[ "${1:-}" == "--clean" ]]; then
  rm -rf build
fi

if [[ ! -d sms-port/.git ]]; then
  echo "== Downloading the PC port (sms-port) and its decompilation"
  git clone "$SMS_PORT_URL" sms-port
  git -C sms-port checkout -q "$SMS_PORT_COMMIT"
  git -C sms-port submodule update --init --recursive
fi

# Apply each patch once (a patch that is already applied is skipped).
for p in patches/sms-port/*.patch; do
  if git -C sms-port apply --reverse --check "../$p" 2>/dev/null; then
    continue
  fi
  echo "== Applying $p"
  git -C sms-port apply "../$p"
done

echo "== Configuring"
cmake -S . -B build -DCMAKE_TOOLCHAIN_FILE="$VITASDK/share/vita.toolchain.cmake" -DCMAKE_BUILD_TYPE=RelWithDebInfo
echo "== Building with $JOBS jobs"
cmake --build build -j "$JOBS"
echo
ls -la build/sms.vpk
echo "SUCCESS: build/sms.vpk"
