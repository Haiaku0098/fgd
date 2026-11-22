# PS3 Universal K&M Mapper — Phase 1 (USB Input Tester)

Paket ini berisi seluruh source code, `Makefile`, `ICON0.PNG`, dan skrip otomatisasi build untuk menghasilkan **`phase1_usb_tester.pkg`**.

## Opsi A: Build Otomatis di Cloud (Tanpa Instal Compiler di PC)
1. Buat repository baru (boleh Private) di **GitHub**.
2. Upload seluruh isi folder ZIP ini (termasuk folder `.github`) ke repository tersebut.
3. Buka tab **Actions** di repository GitHub Anda -> klik workflow **Build PS3 Phase 1 PKG** -> klik **Run workflow**.
4. Tunggu ~30 detik hingga selesai, lalu download **`phase1_usb_tester_ps3.zip`** dari bagian **Artifacts** yang berisi file **`phase1_usb_tester.pkg`** siap instal!

## Opsi B: Build 1-Perintah di Ubuntu / WSL2
1. Ekstrak ZIP ini, buka terminal di dalam folder `phase1_usb_tester/`.
2. Jalankan:
   ```bash
   chmod +x build_ubuntu.sh
   ./build_ubuntu.sh
   ```
3. File `phase1_usb_tester.pkg` akan langsung muncul di folder tersebut.

## Instalasi di PS3 CFW Evilnat
1. Salin `phase1_usb_tester.pkg` ke root USB Flashdisk (**FAT32 / MBR**).
2. Di XMB PS3: **Package Manager -> Install Package Files -> Standard** -> pilih `phase1_usb_tester.pkg`.
3. Jalankan aplikasi **PS3 K&M USB Tester (Phase 1)** dan uji koneksi keyboard serta mouse USB.
