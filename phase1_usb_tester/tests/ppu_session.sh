#!/usr/bin/env bash
# Builds an isolated RPCS3 test executable. It is never packaged in the app.
set -eu
cd "$(dirname "$0")/.."
mkdir -p build
flags=()
for fn in ioPadLddGetPortNo ioKbGetInfo ioKbInit ioKbEnd ioKbGetConfiguration ioKbSetCodeType ioKbSetReadMode ioKbRead ioMouseGetInfo ioMouseInit ioMouseEnd ioMouseGetData; do
    flags+=("-Wl,--wrap=$fn")
done
ppu-gcc -std=gnu99 -DKM_VSH -DKM_HID_MOCK -Iinclude -Iplugin -I"$PSL1GHT/ppu/include" -O2 -mhard-float \
    tests/session.c src/{inputs,mapper,profile,virtual_pad,diagnostics}.c plugin/session.c plugin/hid.c plugin/hid_test.c plugin/portable.c \
    "${flags[@]}" -L"$PSL1GHT/ppu/lib" -lsysutil -lio -lrt -llv2 -o build/ppu_session.elf
ppu-strip build/ppu_session.elf -o build/test-session.elf
sprxlinker build/test-session.elf
make_self build/test-session.elf build/test-session.self >/dev/null
