# PS3 K&M USB Tester v1.01

Aplikasi homebrew PS3 ini menguji keyboard dan mouse USB dari XMB. Panel menampilkan tombol terakhir, modifier kiri, klik, pergerakan, scroll, serta jumlah paket. Jika ada beberapa perangkat sejenis, aplikasi menampilkan satu port aktif untuk setiap jenis. Pemetaan input ke DualShock 3 belum termasuk dalam fase ini.

## Instalasi dan uji pada PS3 CFW

1. Buka [Actions](https://github.com/Haiaku0098/fgd/actions/workflows/main.yml), pilih build **v1.01** yang berhasil, lalu unduh dan ekstrak artefak `phase1_usb_tester_ps3`.
2. Salin hanya `phase1_usb_tester.pkg` ke direktori utama flashdisk FAT32. Di XMB pilih **Package Manager → Install Package Files → Standard**.
3. Pastikan judul di XMB menjadi **PS3 K&M USB Tester v1.01**. ID aplikasi tetap `KMUSB0001` sehingga paket ini memperbarui versi lama.
4. Untuk uji pertama, biarkan flashdisk terpasang dan lepaskan keyboard serta mouse. Buka aplikasi dan tunggu sampai layar **LIVE INPUT** muncul dengan status **DISCONNECTED**.
5. Sambungkan keyboard dan mouse. Coba huruf, Shift, klik dan scroll. Keluar dengan menekan Esc atau melalui **PS → Quit Game**. Jika Esc tertahan saat tersambung, lepas dulu lalu tekan lagi.

## Jika aplikasi kembali ke XMB

Periksa bagian terakhir dari `km_phase1.log`. Aplikasi menambahkan catatan mulai dari penanda `=== KM USB Tester v1.01 [1] main ===` ke lokasi yang bisa ditulis saat startup.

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

## Catatan startup

Pada SDK ini, konstruktor `init_metalock` milik newlib dan `__glob_file_init` milik PSL1GHT menggunakan prioritas yang sama. Linker harus menempatkan kode dari `-lrt -llv2` sebelum libc agar inisialisasi kunci terjadi lebih dahulu ketika daftar konstruktor dijalankan dari belakang. Urutan yang salah dapat menghentikan proses sebelum log pertama dibuat.

Skrip build memeriksa urutan tersebut pada ELF. Opsi `--test` juga menjalankan simulasi input, tampilan dan kondisi gagal di komputer dengan AddressSanitizer dan UndefinedBehaviorSanitizer. Pengujian perangkat fisik tetap diperlukan untuk memastikan kompatibilitas CFW, output TV dan perangkat USB tertentu.
