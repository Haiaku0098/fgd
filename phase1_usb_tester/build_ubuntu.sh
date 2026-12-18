#!/usr/bin/env bash
set -euo pipefail
cd -- "$(dirname -- "${BASH_SOURCE[0]}")"

# Reproduce the compiler and SDK from Actions run 15 without building GCC locally.
ps3dev_rev=ae86d7c283bebca0a0aaab670183ef869307f8ba
export PSL1GHT_REF=dd4e8c9be744e3273d665c393fa6d97a87402e2e
export PS3TOOLCHAIN_RELEASE_TAG=nightly-2026-06-16
toolchain_sha=ce9a7c8323261a004100cf60a03770f6a1ae6ea0562fb579785737b6e04489a9
default_sdk="$HOME/.cache/kmusb/ps3dev-${PSL1GHT_REF:0:12}-${PS3TOOLCHAIN_RELEASE_TAG}"
export PS3DEV="${PS3DEV:-${PSL1GHT:-$default_sdk}}"
export PSL1GHT="${PSL1GHT:-$PS3DEV}"
export PATH="$PS3DEV/bin:$PS3DEV/ppu/bin:$PS3DEV/spu/bin:$PATH"

if [[ ! -f "$PSL1GHT/ppu_rules" || ! -f "$PSL1GHT/ppu/lib/libio.a" ]]; then
    if [[ "$PS3DEV" != "$default_sdk" || "$PSL1GHT" != "$default_sdk" ]]; then
        echo 'SDK tidak lengkap. Jalankan env -u PS3DEV -u PSL1GHT bash build_ubuntu.sh untuk SDK terpisah.' >&2
        exit 1
    fi
    [[ "$(uname -sm)" == 'Linux x86_64' ]] || { echo 'Auto-install memerlukan Ubuntu/WSL2 x86_64.' >&2; exit 1; }
    elevate=()
    if (( EUID != 0 )); then elevate=(sudo); fi
    "${elevate[@]}" apt-get update
    "${elevate[@]}" apt-get install -y build-essential git curl ca-certificates autoconf automake \
        bison flex libelf-dev texinfo libncurses-dev python3 python-is-python3 python3-setuptools \
        libtool libtool-bin bzip2 xz-utils zlib1g-dev libgmp-dev libmpfr-dev libmpc-dev \
        pkg-config libssl-dev clang patch subversion wget

    tmp=$(mktemp -d)
    trap 'rm -rf -- "$tmp"' EXIT
    git init -q "$tmp/ps3dev"
    git -C "$tmp/ps3dev" fetch -q --depth=1 https://github.com/ps3dev/ps3dev.git "$ps3dev_rev"
    git -C "$tmp/ps3dev" checkout -q --detach FETCH_HEAD
    export PS3DEV_BUILD_DIR="$tmp/build"
    mkdir -p "$PS3DEV_BUILD_DIR/downloads"
    asset=ps3dev-linux-X64.tar.gz
    archive="$PS3DEV_BUILD_DIR/downloads/$PS3TOOLCHAIN_RELEASE_TAG-$asset"
    curl -fLsS --retry 3 "https://github.com/ps3dev/ps3toolchain/releases/download/$PS3TOOLCHAIN_RELEASE_TAG/$asset" -o "$archive"
    echo "$toolchain_sha  $archive" | sha256sum -c -
    # The tester links only PSL1GHT libraries. Stage 3 (ports) is unnecessary.
    (cd "$tmp/ps3dev" && bash ./build-all.sh 1 2)
fi

if [[ "$PS3DEV" == "$default_sdk" ]]; then
    grep -F "PSL1GHT $PSL1GHT_REF " "$PS3DEV/build.txt"
fi
ppu-gcc --version
make clean
make pkg
python3 tests/check_startup.py
if [[ "${1:-}" == --test ]]; then bash tests/run.sh; fi
test -s phase1_usb_tester.pkg
test -s phase1_usb_tester.self
sha256sum phase1_usb_tester.pkg phase1_usb_tester.self > SHA256SUMS
cat SHA256SUMS
