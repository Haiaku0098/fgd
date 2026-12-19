# PS3 K&M Mapper v1.10

Pilih fungsi DualShock 3 di layar, lalu tentukan sendiri tombol keyboard atau klik mouse yang memicunya. Misalnya, pilih **Cross (X)** dan tekan **Spasi**. Saat Spasi ditekan di layar uji, tombol X menyala. Diagram juga menunjukkan gerakan kedua analog.

Versi ini menjalankan pemetaan dan uji stik virtual selama aplikasi terbuka. Setelah aplikasi ditutup, stik virtual dilepas. Belum ada plugin latar belakang untuk mengendalikan game lain. Tombol PS tetap milik sistem.

## Instalasi dan uji pertama

1. Unduh artefak `km_mapper_ps3` dari [Actions](https://github.com/Haiaku0098/fgd/actions/workflows/main.yml) yang berhasil, lalu ekstrak ZIP. Folder dan nama file build masih memakai `phase1_usb_tester` demi kompatibilitas.
2. Salin `phase1_usb_tester.pkg` ke direktori utama flashdisk FAT32. Di XMB pilih **Package Manager → Install Package Files → Standard**. Paket dengan ID `KMUSB0001` memperbarui tester v1.01.
3. Pastikan judulnya **PS3 K&M Mapper v1.10**. Sambungkan keyboard, buka aplikasi, lalu tekan Ctrl kiri. Gambar Cross (X) seharusnya menyala hijau. Mouse tidak wajib.
4. Tekan **F1**, pilih **Cross (X)**, tekan **Enter**, lepas tombol, lalu tekan **Spasi**. Simpan dengan **F2** dan kembali dengan **Esc**. Coba Spasi, tutup dan buka lagi untuk memeriksa profil.
5. Opsional, tekan **F5** atau **Start** pada stik fisik di layar uji. Tahan tombol yang dipetakan. Pesan **Input terbaca** hanya muncul setelah laporan non-netral yang dikirim cocok dengan hasil pembacaan port virtual melalui `ioPadGetData`. Jika muncul kode LDD, catat pesan itu beserta versi CFW. Pengeditan dan uji lokal tetap tersedia.

## Mengatur profil

| Fungsi | Keyboard | Stik fisik |
| --- | --- | --- |
| Masuk ke Edit mapping | F1 | X |
| Pilih baris | Panah atas / bawah | D-pad atas / bawah |
| Ganti kategori | Panah kiri / kanan | L1 / R1 atau D-pad kiri / kanan |
| Ubah tombol terpilih | Enter, lalu tombol baru atau klik mouse | X, lalu tombol baru atau klik mouse |
| Hapus keyboard / klik mouse | Del / Backspace | — |
| Simpan profil | F2 | Segitiga |
| Kembalikan bawaan | F3 lalu Enter | Kotak lalu X |
| Batal atau kembali ke layar uji | Esc | Lingkaran |
| Buka atau tutup diagnostik USB | F4 | Lingkaran untuk kembali |
| Uji atau lepas stik virtual | F5 | Start |
| Keluar dari layar uji | Esc | PS → Quit Game |

Setiap fungsi dapat memiliki satu tombol keyboard dan satu klik mouse sekaligus. Jika input sudah dipakai, kedua fungsi bertukar input sejenis. Ctrl, Alt dan Shift kiri serta kanan bisa diatur terpisah. Tombol yang tersedia bergantung pada kode yang dikirim perangkat melalui API keyboard PS3.

Untuk memilih Esc sebagai tombol mapping, tekan F12 pada baris yang dipilih di menu Edit. Untuk memilih F12 sendiri, gunakan Enter lalu F12. Jika Esc, F1, F4 atau F5 sudah dipetakan, gunakan **Ctrl kiri + Alt kiri** bersama pintasan tersebut saat di layar uji.

| Fungsi awal | Keyboard | Mouse |
| --- | --- | --- |
| Cross, Circle, Square, Triangle | Ctrl kiri, C, R, E | — |
| L1, R1 | Q, F | — |
| L2, R2 | Z, X | Klik kanan, klik kiri |
| L3, R3 | Shift kiri, V | Klik tengah untuk R3 |
| Start, Select | Enter, Tab | — |
| D-pad | Panah | — |
| Analog kiri, urutan atas, kiri, bawah, kanan | W, A, S, D | — |
| Analog kanan, urutan atas, kiri, bawah, kanan | I, J, K, L | Gerakan mouse |

Di menu Edit, gunakan **- / +** untuk sensitivitas 1–20, **F6** untuk membalik sumbu Y mouse, **F7 / F8** untuk deadzone 0–10 satuan gerakan per laporan, dan **F9** untuk memilih analog kanan, analog kiri atau menonaktifkan gerakan mouse. Posisi pusat analog adalah 128 pada kedua sumbu. Keyboard punya prioritas pada sumbu yang ditekan.

Perubahan langsung berlaku untuk pengujian. Simpan sebelum keluar melalui XMB. Dua file bergantian menyimpan satu profil di `/dev_hdd0/game/KMUSB0001/USRDIR/km_map0.bin` dan `km_map1.bin`. Saat penulisan terputus, aplikasi dapat kembali ke salinan yang masih valid. Log diagnostik tidak menyimpan urutan tombol.

## Jika aplikasi kembali ke XMB

Periksa bagian terakhir dari `km_phase1.log`. Aplikasi menambahkan catatan mulai dari penanda `=== KM Mapper v1.10 [1] main ===` ke lokasi yang bisa ditulis saat startup.

- `/dev_hdd0/tmp/km_phase1.log`
- `/dev_hdd0/game/KMUSB0001/USRDIR/km_phase1.log`
- `/dev_usb000/km_phase1.log` atau `/dev_usb001/km_phase1.log`

| Penanda terakhir | Arti |
| --- | --- |
| Belum ada penanda versi | Periksa judul aplikasi dan lokasi log. Proses mungkin berhenti sebelum masuk ke main. |
| `[2]` sampai `[4]` | Inisialisasi RSX, resolusi atau pendaftaran buffer |
| `[5] First flip complete` | Pertukaran buffer pertama berhasil |
| `[6]` dan `[7]` | Inisialisasi USB dan awal pembacaan input |
| `[8] 120 live frames OK` | Aplikasi berhasil menampilkan 120 frame pengujian |
| `ERROR` atau `[9]` | Cari nama fungsi dan kode error, atau alasan keluar pada baris sebelumnya |

Saat melaporkan masalah, sertakan blok log sesi terbaru, versi CFW dan resolusi XMB. Aplikasi tidak menulis tombol yang diketik ke log.

## Build

GitHub Actions dan build lokal menggunakan versi yang sama dari PS3DEV, toolchain serta PSL1GHT saat memasang SDK otomatis. Di Ubuntu atau WSL2 x86_64 jalankan dari akar repository.

```bash
cd phase1_usb_tester
bash build_ubuntu.sh --test
```

Pemasangan pertama menggunakan `sudo` untuk dependensi Ubuntu dan menyimpan SDK di `~/.cache/kmusb`. Jika sudah memiliki SDK, atur `PS3DEV` dan `PSL1GHT` ke lokasi instalasinya. Untuk memaksa penggunaan SDK proyek, jalankan `env -u PS3DEV -u PSL1GHT bash build_ubuntu.sh --test`.

File keluaran berada di `phase1_usb_tester/`. Gunakan `sha256sum -c SHA256SUMS` untuk memeriksa PKG dan SELF. File SELF terpisah tidak diperlukan untuk instalasi PKG.

Bila variabel `FRAMES` berisi lokasi absolut direktori yang sudah ada saat menjalankan pengujian, simulator juga menulis beberapa tampilan aplikasi dalam format PPM. Masker teks sudah tersedia di `include/glyphs.h`. Sumber pembuatnya ada di `tools/glyphs.py` dan lisensi font di `data/USRDIR/FONT-LICENSE.txt`.

## Catatan startup

Pada SDK ini, konstruktor `init_metalock` milik newlib dan `__glob_file_init` milik PSL1GHT menggunakan prioritas yang sama. Linker harus menempatkan kode dari `-lrt -llv2` sebelum libc agar inisialisasi kunci terjadi lebih dahulu ketika daftar konstruktor dijalankan dari belakang. Urutan yang salah dapat menghentikan proses sebelum log pertama dibuat.

Skrip build memeriksa urutan tersebut pada ELF. Opsi `--test` juga menjalankan simulasi input, tampilan dan kondisi gagal di komputer dengan AddressSanitizer dan UndefinedBehaviorSanitizer. Pengujian perangkat fisik tetap diperlukan untuk memastikan kompatibilitas CFW, output TV dan perangkat USB tertentu.
