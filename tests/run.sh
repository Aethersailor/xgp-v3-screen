#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
set -eu

repo=$(cd "$(dirname "$0")/.." && pwd)
mkdir -p "${1:?usage: sh tests/run.sh BUILD_DIRECTORY}"
work=$(cd "$1" && pwd)
prefix="$work/native-deps"
export CMAKE_BUILD_PARALLEL_LEVEL=${CMAKE_BUILD_PARALLEL_LEVEL:-4}

fetch_source() (
    set -e
    name=$1 url=$2 checksum=$3
    dest="$work/sources/$name-$checksum/$name"
    if [ ! -f "$dest/.extracted" ]; then
        mkdir -p "$dest"
        archive="$dest.tar.gz"
        curl -fLsS --retry 3 "$url" -o "$archive"
        printf '%s  %s\n' "$checksum" "$archive" | sha256sum -c - >&2
        tar -xzf "$archive" --strip-components=1 -C "$dest"
        rm "$archive"
        touch "$dest/.extracted"
    fi
    printf '%s\n' "$dest"
)

# Use the OpenWrt library revisions from the rockchip/armv8 SDK.
ubox_source=$(fetch_source libubox https://codeload.github.com/openwrt/libubox/tar.gz/a396f38a8568a1d670c240465cd8d24fdfdf6463 ba9c06eecb95aac050140719635073bd997d10d9c111df12f1e787b2940419dd)
uci_source=$(fetch_source uci https://codeload.github.com/openwrt/uci/tar.gz/66127cd76c5d0bd46d5a90302cc6110f53a4e2f8 3c29f63e67c548e2662c77814e1c692cef99926ebe135fc6a185ca925d4b0abe)
for source in "$ubox_source" "$uci_source"; do
    build="$work/build-$(basename "$source")"
    cmake -S "$source" -B "$build" -DBUILD_LUA=OFF -DBUILD_EXAMPLES=OFF \
        -DCMAKE_PREFIX_PATH="$prefix" -DCMAKE_INSTALL_PREFIX="$prefix"
    cmake --build "$build"
    cmake --install "$build"
done

commit=$(sed -n 's/^LVGL_COMMIT:=//p' "$repo/Makefile")
hash=$(sed -n 's/^[[:space:]]*HASH:=//p' "$repo/Makefile")
lvgl_source=$(fetch_source lvgl "https://codeload.github.com/lvgl/lvgl/tar.gz/$commit" "$hash")
cmake -S "$repo/src" -B "$work/build" -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_PREFIX_PATH="$prefix" -DEXECUTABLE_OUTPUT_PATH="$work/build/bin" \
    -DXGP_LVGL_DIR="$lvgl_source" -DXGP_BUILD_TESTS=ON
cmake --build "$work/build"
PATH="$prefix/bin:$PATH" LD_LIBRARY_PATH="$prefix/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}" \
    ctest --test-dir "$work/build" --output-on-failure
