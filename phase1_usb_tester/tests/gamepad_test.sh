#!/usr/bin/env bash
# Optional, local-only integration test. Supply a checkout of the original
# GamePad Test. Neither its code nor its assets are shipped in the mapper.
set -euo pipefail
root=$(realpath "$1")
cd "$(dirname "$0")/.."
: "${PS3DEV:?Set PS3DEV to the SDK path}"
out="$PWD/build/gamepad-test"
options=()
if [[ "${2:-}" == --live ]]; then
    options+=(-DKM_LIVE_ONLY)
    out="$PWD/build/gamepad-live"
fi
ports="$PS3DEV/portlibs/ppu"
mkdir -p "$out"
cp "$root/data/PS_ttf.bin" "$out/PS_ttf.bin"
printf 'extern const unsigned char PS_ttf_bin[];\n#define PS_ttf_bin_size %d\n' \
    "$(wc -c < "$out/PS_ttf.bin")" > "$out/PS_ttf_bin.h"
cat > "$out/font.S" <<'ASM'
.section .rodata
.balign 16
.global PS_ttf_bin
PS_ttf_bin:
.incbin "PS_ttf.bin"
ASM
ppu-gcc "${options[@]}" -std=gnu99 -mcpu=cell -O2 -mhard-float -DKM_VSH -DKM_HID_MOCK \
    -Iinclude -Iplugin -I"$root/source" -I"$out" -I"$PS3DEV/ppu/include" \
    -I"$ports/include" -I"$ports/include/freetype2" -Wa,-I"$out" \
    "$root/source/main.c" "$root/source/pad.c" "$out/font.S" tests/gamepad_test.c \
    src/{virtual_pad,inputs,mapper,profile}.c plugin/{hid,hid_test,session}.c \
    -Wl,--wrap=ps3pad_read -Wl,--wrap=ioKbRead -Wl,--wrap=ioKbGetInfo \
    -Wl,--wrap=ioKbGetConfiguration -Wl,--wrap=ioKbSetCodeType -Wl,--wrap=ioKbSetReadMode \
    -Wl,--wrap=ioMouseGetInfo \
    -L"$ports/lib" -L"$PS3DEV/ppu/lib" -lfont3d -ltiny3d -lfreetype -lpng -lz \
    -lrsx -lgcm_sys -lio -lsysutil -lsysmodule -lm -lrt -llv2 -o "$out/test.elf"
ppu-strip "$out/test.elf" -o "$out/test.stripped.elf"
sprxlinker "$out/test.stripped.elf"
make_self "$out/test.stripped.elf" "$out/test.self" >/dev/null
