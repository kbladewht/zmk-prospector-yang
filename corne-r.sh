#!/bin/bash
export PATH="/c/Users/dellht/AppData/Local/Programs/Python/Python314/Scripts:$PATH"
export PATH="/c/Users/dellht/AppData/Local/Programs/Python/Python314:$PATH"
export PATH="/c/Program Files/Git/cmd:$PATH"
export PATH="/c/Program Files/CMake/bin:$PATH"
export ZEPHYR_TOOLCHAIN_VARIANT=zephyr
export ZEPHYR_SDK_INSTALL_DIR="D:/zephyr-sdk-0.16.9"

set -euo pipefail

repo=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
workspace="/d/project/GitHub/.kl-touch-workspace"

export ZEPHYR_BASE="$workspace/zephyr"
export Zephyr_DIR="$ZEPHYR_BASE/share/zephyr-package/cmake"

module="$repo/hardware/prospector-zmk-module"
if command -v cygpath >/dev/null 2>&1; then
  module_cmake=$(cygpath -m "$module")
  repo_cmake=$(cygpath -m "$repo")
else
  module_cmake=$module
  repo_cmake=$repo
fi

board="nice_nano_k"
shield="corne_right"
build_dir="$workspace/build-corne-right"

# The workspace ZMK app ships its own corne shield with the same name, which
# would override the ported one during shield discovery. Hide it for this build.
ws_corne="$workspace/zmk/app/boards/shields/corne"
ws_corne_bak="$workspace/zmk/app/boards/corne.__corne_r_disabled"
restore_ws_corne() {
  if [[ -d $ws_corne_bak ]]; then
    rm -rf -- "$ws_corne"
    mv -- "$ws_corne_bak" "$ws_corne"
  fi
}
if [[ -d $ws_corne ]]; then
  restore_ws_corne
  trap restore_ws_corne EXIT
  mv -- "$ws_corne" "$ws_corne_bak"
fi

restore_ws_rgb() {
  python "$repo/scripts/patch-zmk-rgb.py" restore "$workspace/zmk/app"
}
restore_ws_split() {
  python "$repo/scripts/patch-zmk-split-reset.py" restore "$workspace"
}
restore_ws_rgb
restore_ws_split
python "$repo/scripts/patch-zmk-rgb.py" apply "$workspace/zmk/app"
python "$repo/scripts/patch-zmk-split-reset.py" apply "$workspace"
trap 'restore_ws_rgb; restore_ws_split; restore_ws_corne' EXIT

echo "Building: board=$board shield=$shield (ported from golden source)"
echo "Board/shield source: $repo"

command=(west build -p always -s "$workspace/zmk/app" -d "$build_dir"
  -b "$board" -S studio-rpc-usb-uart -S zmk-usb-logging --
  "-DCMAKE_PREFIX_PATH=$Zephyr_DIR"
  "-DBOARD_ROOT=$repo_cmake"
  "-DSHIELD=$shield"
  "-DCONFIG_ZMK_BLE=y"
  "-DZMK_EXTRA_MODULES=$module_cmake;$repo_cmake")
cd -- "$workspace"
"${command[@]}"
restore_ws_rgb
restore_ws_split
restore_ws_corne
trap - EXIT

SRC_FILE="$build_dir/zephyr/zmk.uf2"
FILE_SUFFIX="corne_right"

DRIVE_P="E"
. "$repo/common.sh"

stamp=$(date +%H%M)
echo "Copying $SRC_FILE to /c/Users/dellht/Downloads/zmk_${FILE_SUFFIX}_${stamp}.uf2"
cp "$SRC_FILE" "/c/Users/dellht/Downloads/zmk_${FILE_SUFFIX}_${stamp}.uf2"

if [[ ${SKIP_FLASH:-0} == 1 ]]; then
  echo "SKIP_FLASH=1: skipping bootloader polling and drive copy."
  exit 0
fi

polling_check
DEST_FILE="${DRIVE_P}:/flash_${FILE_SUFFIX}.uf2"
echo "Copying $SRC_FILE to $DEST_FILE"
cp "$SRC_FILE" "$DEST_FILE"
