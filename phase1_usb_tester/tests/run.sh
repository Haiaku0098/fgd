#!/usr/bin/env bash
set -eu
cd -- "$(dirname -- "$0")/.."
: "${PSL1GHT:?Set PSL1GHT to your PS3DEV directory first}"
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
flags=(-std=gnu99 -g -O1 -Wall -Wextra -Werror -fno-omit-frame-pointer -no-pie
       -fsanitize=address,undefined -Itests/mocks -Iinclude -idirafter "$PSL1GHT/ppu/include")
gcc "${flags[@]}" -Wno-unused-parameter -c tests/host.c -o "$tmp/host.o"
gcc "${flags[@]}" src/*.c "$tmp/host.o" -Wl,--wrap=fopen,--wrap=usleep,--wrap=label,--wrap=app_frame -o "$tmp/test"
gcc "${flags[@]}" -Wno-unused-parameter -DKM_VSH -Iplugin tests/session.c plugin/session.c plugin/hid.c plugin/hid_test.c plugin/portable.c \
    src/{inputs,mapper,profile,virtual_pad}.c -o "$tmp/session"
gcc "${flags[@]}" -Wno-unused-parameter -DKM_VSH -DKM_LIVE_ONLY -Iplugin tests/session.c plugin/session.c \
    src/{inputs,mapper,virtual_pad}.c -o "$tmp/live"
cp tests/cases.py "$tmp/"
cd "$tmp"
# The PS3 process holds the scanout memory until process teardown.
export ASAN_OPTIONS=detect_leaks=0 UBSAN_OPTIONS=halt_on_error=1
./session
./live
python3 cases.py
