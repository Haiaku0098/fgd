#!/usr/bin/env bash
set -e

echo "=== PS3 K&M Mapper - Phase 1 Auto Builder ==="

if [ -z "$PSL1GHT" ] || [ ! -d "$PSL1GHT/ppu" ]; then
    echo "[INFO] PSL1GHT belum terpasang. Menginstal dependensi & ps3toolchain..."
    sudo apt-get update && sudo apt-get install -y \
        build-essential git cmake autoconf automake bison flex texinfo \
        libncurses5-dev libgmp-dev libmpfr-dev libmpc-dev zlib1g-dev \
        libssl-dev libelf-dev python3 python3-pip pkg-config wget curl

    export PS3DEV=/usr/local/ps3dev
    export PSL1GHT=$PS3DEV
    export PATH=$PATH:$PS3DEV/bin:$PS3DEV/ppu/bin:$PS3DEV/spu/bin

    sudo mkdir -p "$PS3DEV"
    sudo chown -R "$USER:$USER" "$PS3DEV"

    TMP_DIR=$(mktemp -d)
    git clone https://github.com/ps3dev/ps3toolchain.git "$TMP_DIR/ps3toolchain"
    (cd "$TMP_DIR/ps3toolchain" && ./toolchain.sh)
    rm -rf "$TMP_DIR"
fi

make clean
make pkg

echo ""
echo "[SUKSES] File siap diinstal ke PS3:"
ls -lh phase1_usb_tester.pkg phase1_usb_tester.self
