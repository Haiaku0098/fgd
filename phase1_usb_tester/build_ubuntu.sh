#!/usr/bin/env bash
set -euo pipefail
cd -- "$(dirname -- "$0")"

# This pinned official bundle contains GCC 13, the PRX runtime, libvsh and prxgen.
tag=nightly-2026-12-18
sdk_sha=3bba4b949e1c01f6bda368faab309045af54799ee971e955f81dc5d0a3faa929
psl1ght_rev=280ed5d20a98c9b212e9a0a9c8f006ff1d9f18ca
sdk_root="$HOME/.cache/kmusb/$tag"
export PS3DEV="${PS3DEV:-${PSL1GHT:-$sdk_root/ps3dev}}"
export PSL1GHT="${PSL1GHT:-$PS3DEV}"
export PATH="$PS3DEV/bin:$PS3DEV/ppu/bin:$PS3DEV/spu/bin:$PATH"

if [[ "$PS3DEV" == "$sdk_root/ps3dev" ]]; then
    if [[ ! -f "$PS3DEV/build.txt" ]]; then
        [[ "$(uname -sm)" == 'Linux x86_64' ]] || { echo 'SDK otomatis memerlukan Linux x86_64.' >&2; exit 1; }
        mkdir -p "$sdk_root"
        tmp=$(mktemp -d "$sdk_root/install.XXXXXX")
        trap 'rm -rf -- "$tmp"' EXIT
        curl -fLsS --retry 3 "https://github.com/ps3dev/ps3dev/releases/download/$tag/ps3dev-linux-X64.tar.gz" -o "$tmp/sdk.tar.gz"
        echo "$sdk_sha  $tmp/sdk.tar.gz" | sha256sum -c -
        tar -xzf "$tmp/sdk.tar.gz" -C "$tmp"
        grep -F "PSL1GHT $psl1ght_rev " "$tmp/ps3dev/build.txt"
        mv "$tmp/ps3dev" "$sdk_root/"
    fi
    grep -F "PSL1GHT $psl1ght_rev " "$PS3DEV/build.txt"
fi
if [[ ! -x "$PS3DEV/bin/make_sprx" || ! -x "$PS3DEV/bin/prxgen" || ! -f "$PSL1GHT/ppu/lib/libvsh.a" ]]; then
    echo "SDK belum mendukung VSH. Jalankan env -u PS3DEV -u PSL1GHT bash build_ubuntu.sh --test" >&2
    exit 1
fi
ppu-gcc --version
name=$(make -s name)
make clean
make pkg
python3 tests/check_startup.py "$name"
prxgen check build/km_mapper.prx
make -C plugin PORTABLE=1
prxgen check build/km_hid.prx
ppu-nm build/km_hid.prx.elf > build/km_hid.symbols
if grep -Fq "'sys_fs'" build/km_hid.prx.check ||
   grep -Eq ' (km_read|km_write|ioKbRead|ioMouseGetData)$' build/km_hid.symbols ||
   grep -aFq '/dev_hdd0/' build/km_hid.prx; then
    echo "Unexpected file or regular keyboard/mouse dependency in standalone HID test" >&2
    exit 1
fi
cp build/km_hid.sprx "build/KM-HID-${name#KMUSB0001-}.sprx"
cmp build/km_mapper.sprx build/pkg/USRDIR/km_mapper.sprx
python3 tests/check_release.py "$name"

# Do not include disk access, raw HID or networking in the temporary module.
make -C plugin LIVE=1
prxgen check build/km_live.prx
ppu-nm build/km_live.prx.elf > build/km_live.symbols
if grep -Eq "'(sys_fs|cellUsbd|sys_net)'" build/km_live.prx.check ||
   grep -Eq ' (km_read|km_write|sysLv2Fs\w+|ioPadGetData|usbRegister\w+|netSocket|fopen)$' build/km_live.symbols ||
   grep -aEq '/dev_(hdd|usb|flash)|boot_plugins\.txt' build/km_live.prx; then
    echo "Unexpected dependency in USB live module" >&2
    exit 1
fi
for symbol in live_begin ioKbRead ioMouseGetData ioPadLddDataInsert; do
    grep -Eq " $symbol$" build/km_live.symbols
done
live="KM-LIVE-${name#KMUSB0001-}"
mkdir -p build/usb
cp build/km_live.sprx "build/usb/$live.sprx"
cp data/USB.txt build/usb/BACA-DULU.txt
python3 tools/usb_check.py "build/usb/$live.sprx"
(cd build/usb && sha256sum "$live.sprx" > SHA256SUMS)

if [[ "${1:-}" == --test ]]; then
    bash tests/run.sh
    bash tests/ppu_session.sh
fi
test -s "$name.pkg"
test -s "$name.self"
sha256sum "$name.pkg" "$name.self" > SHA256SUMS
cat SHA256SUMS
if [[ -n "${GITHUB_OUTPUT:-}" ]]; then
    echo "release=$name" >> "$GITHUB_OUTPUT"
    echo "usb_name=$live" >> "$GITHUB_OUTPUT"
fi
