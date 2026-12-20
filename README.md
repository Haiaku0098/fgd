# PS3 K&M Mapper v1.33

Mapper keyboard dan mouse untuk PS3 CFW, dengan dua mode kontrol bergaya GTA V PC dan profil berdasarkan Title ID. Aplikasi menyertakan plugin VSH eksperimental `km_mapper.sprx`. Mode bawaan F9 mengirim input lewat stik virtual LDD di XMB, menu PS dan game PS3 sampai plugin dilepas atau konsol dimulai ulang. Kompatibilitas input USB di latar belakang dan penerimaan stik LDD perlu diuji pada setiap konsol dan game.
Di v1.33, F4 memisahkan jumlah paket berkode (Paket) dari perubahan bit modifier (Mod). Di XMB, arah kembali netral setelah 350 ms tanpa paket baru. Pada keyboard yang hanya mengirim perubahan, tahan arah bisa berhenti lebih cepat. Dalam game, jika tiga detik pertama tidak ada input, mapper memeriksa mode keyboard sekali dan memulihkan RAW/PACKET jika berubah. K5 masih mungkin terjadi jika sistem tidak mengirim data ke VSH.


## Uji USB v1.33 tanpa instalasi

**Hentikan pemasangan PKG pada konsol yang mengalami 8001002C dan masuk Safe Mode.** Ada laporan kegagalan pada v1.27 dan v1.31. Penyebab konsol mati belum diketahui. Biarkan aplikasi dan profil lama tetap terpasang. Tunggu XMB stabil dan cadangkan penyimpanan penting. Jangan mengubah Cobra, daftar startup atau firmware untuk menjalankan uji ini.

Unduh **KM-LIVE-v1.33** dari [GitHub Actions](https://github.com/Haiaku0098/fgd/actions/workflows/main.yml). Baca [petunjuk USB](phase1_usb_tester/data/USB.txt). Versi uji ini menggunakan preset bawaan dan tidak membuka berkas di konsol. Editor dan profil yang tersimpan di HDD tetap terpisah.

1. Ekstrak ZIP. Salin hanya `KM-LIVE-v1.33.sprx` ke direktori utama flashdisk FAT32. Halaman `Cek-KM.html` dalam ZIP bisa memeriksa salinan SPRX dan PKG lama di HP atau PC tanpa internet. Hasil cocok tidak menjamin kompatibilitas konsol.
2. Gunakan hanya saat webMAN MOD sudah aktif, ada slot kosong dan tidak ada modul KM lain yang berjalan. Pindahkan stik fisik ke P2. Biarkan keyboard terhubung. Di XMB tahan **SELECT** pada stik fisik, lalu tekan **R1** hingga **Plugins Manager**. Pilih berkas KM-LIVE dari USB dan tekan **X** sekali untuk **Load**. Jangan tekan **START** karena dapat menulis daftar startup.
3. Tunggu **X1**, lalu uji W dan S. Periksa **X2** dan gerakan menu. Untuk Gamepad Test, pastikan stik virtual memperoleh P1. Dalam game, uji arah analog kiri dengan W dan lepas. F11 mengganti preset jalan kaki dan kendaraan. Kedua sisi Ctrl, Alt dan Shift dapat digunakan terpisah.
4. Tekan **F12** untuk mengakhiri mapping. Jika tombol tidak diteruskan, matikan PS3 secara normal melalui XMB. Jangan mencabut flashdisk selama sesi. Uji juga berhenti saat editor dibuka atau setelah 90 detik tanpa satu pun aksi yang diterima sejak pemuatan. Modul yang selesai tetap di memori sampai dilepas atau konsol dimulai ulang.

Rujukan [fitur webMAN](https://github.com/aldostools/webMAN-MOD/wiki/Features) dan [Plugins Manager](https://github.com/aldostools/webMAN-MOD/blob/master/_Projects_/vsh_menu/main.c). Uji emulator menyimulasikan keyboard dan tampilan XMB. Akses keyboard selama game pada PS3 fisik perlu dikonfirmasi.

## Aplikasi lengkap dan profil game

Bagian berikut mendokumentasikan aplikasi lengkap untuk pengembangan. PKG v1.33 dibuat untuk pengujian emulator. Dalam mode USB sementara, jangan membuka mapper lama atau mengaktifkan F9. F9 hanya berlaku pada aplikasi lengkap.

### Aktivasi langsung di XMB dan game

1. Pastikan webMAN MOD sudah berjalan. Agar Gamepad Test bisa membaca stik virtual, pindahkan stik fisik ke P2 **sebelum mengaktifkan plugin**. Gunakan **Settings → Accessory Settings → Reassign Controllers**. PS3 yang menentukan port akhir.
2. Biarkan keyboard USB terpasang. Di layar utama mapper tekan **F9 → Enter** pada pilihan **XMB + MENU PS + GAME**. Tunggu **M1** di bagian bawah layar F9. Tekan **Esc dua kali** dan lepaskan semua tombol.
3. Saat muncul **X1** di XMB, periksa nomor stik. Coba W dan S pada daftar menu. Dengan profil Umum bawaan, WASD menjadi arah D-pad, Shift kiri menjadi Cross, R menjadi Circle dan Home menjadi PS. **X2** menunjukkan bahwa stik virtual menerima aksi pertama. Periksa juga apakah pilihan menu benar-benar berpindah.
4. Buka Gamepad Test dan tunggu **GMPADTEST | Stik P1**. Tekan W lalu lepaskan. Analog kiri seharusnya naik lalu kembali ke tengah. Kembali ke XMB lalu buka game lain tanpa mengulang F9. Profil mengikuti Title ID, sementara XMB menggunakan profil Umum. Jika profil sudah diubah, gunakan tombol analog kiri yang tersimpan.
5. **Ctrl kiri + Alt kiri + F10** menjeda atau melanjutkan mapping secara manual. Untuk mengembalikan perilaku lama, buka mapper dan pilih **F9 → F5 → Enter** pada pilihan **HANYA GAME**. Tunggu M1 sebelum keluar. F5 pada layar utama tetap berfungsi sebagai uji stik lokal.

Mode ini mempertahankan satu pendaftaran stik selama perpindahan normal XMB dan game. Saat proses berganti, plugin mengirim posisi netral sampai profil siap dan tombol dilepas. Membuka menu PS, memuat modul dialog atau perubahan tanda intersepsi saja tidak menjeda mode ini. Jika tampilan input teks (OSK) terdeteksi, plugin melepas tombol dan menunggu sampai pengetikan selesai. Membuka editor mapper atau pemutar media memberi kembali kendali perangkat kepada aplikasi tersebut.

Plugin membaca data yang tersedia melalui API PS3. VSH dapat menerima laporan kosong saat game berjalan meskipun keyboard berfungsi di XMB. Dalam kondisi itu, plugin tetap mencoba membaca dan melepas tombol yang sebelumnya aktif. **K5** setelah sekitar 12 detik berarti belum ada aksi keyboard yang terbaca. Uji W lagi dan periksa apakah kode X2 atau K4 muncul. Aktivasi ini tidak mengubah daftar startup konsol.

### Mengetahui apakah plugin berjalan

Di **F9**, pilih mode lalu tekan **Enter** satu kali. Biarkan layar terbuka hingga indikator **M** selesai. Pemeriksaan menggunakan permintaan baru dan balasan dari proses plugin. Nama plugin di daftar webMAN saja belum mengonfirmasi prosesnya aktif.

| Kode | Penjelasan |
| --- | --- |
| M0 | Tunggu hingga 8 detik setelah respons webMAN. |
| M1 | Plugin v1.33 menjawab. Cek X1 dan X2 di XMB untuk mode bawaan, atau lanjutkan ke game jika memakai mode uji. |
| M2 | Tidak ada balasan yang cocok. Periksa pesan webMAN di bagian atas layar. Catat kedua baris. |
| M3 | Versi berbeda. Restart PS3 secara normal dan periksa versi di XMB. |
| M4 | Permintaan pemeriksaan gagal disimpan. Periksa ruang penyimpanan aplikasi. |

Jika tidak ada notifikasi di game, kembali ke mapper setelah uji, tekan **F9** dan periksa **Hasil terakhir** sebelum menekan Enter lagi. Hasil yang masih bertuliskan M1 berarti belum ada status game baru yang tersimpan. Berkas status hanya berisi pesan plugin. Isi ketikan tidak direkam.

### Memilih Ctrl, Shift dan Alt

1. Dari layar utama tekan **F1**, pilih kontrol stik yang ingin diubah, lalu tekan **Enter**. Lepas Enter dan tunggu **RAW / EVENT**. Coba satu tombol, misalnya Ctrl kiri. Saat pemilihan, mapper meminta mode RAW dengan INPUTCHAR. Jika permintaan itu ditolak, layar menampilkan **RAW / PACKET**. Begitu kembali dari pemilihan, mapper memakai PACKET untuk membaca tombol yang ditahan. Periksa tulisan **L Ctrl** di baris itu. Huruf **L** dan **R** menandakan sisi kiri dan kanan.
2. Jika penekanan belum terbaca, coba tahan tombol itu dan ketuk Spasi. Periksa nama tombol yang terpilih. Jika perlu, gunakan pilihan manual. Saat masih menunggu input, tekan **R3** pada stik atau tekan **Esc** sekali untuk kembali ke Edit. Di baris yang sama tekan **F4** atau **R3**. Gunakan panah atau D-pad untuk memilih satu dari enam tombol. Tekan **Enter** atau **X** untuk memasang, lalu **F2** untuk menyimpan. Tombol yang sudah dipakai akan ditukar seperti biasa.
3. Dari layar utama **F4** membuka tes USB. Coba satu tombol setiap kali. Baris **Kiri** dan **Kanan** menampilkan status secara terpisah. Angka 1 berarti ditekan dan 0 berarti dilepas. Pemilihan manual dapat menyimpan mapping meski keyboard belum mengirim input tunggal. Tes USB memeriksa apakah penekanannya terbaca.

### Uji HID untuk K5 pada keyboard USB kabel

K5 dengan V08 I1 menunjukkan bahwa plugin sudah mencoba API keyboard VSH. Modul dialog terdeteksi dan bit intersepsi aktif, tetapi tidak ada laporan tombol aktif selama pengamatan. K5 saja belum menjelaskan penyebabnya. Mulai v1.27 ada uji terpisah menggunakan layanan USB PS3 (cellUsbd). Uji ini bergantung pada sistem menawarkan perangkat ke driver. Plugin tidak melepas driver sistem atau mengubah firmware.

1. Pindahkan stik fisik ke P2 agar P1 kosong. Gunakan keyboard USB kabel untuk memilih **F9 → F8 → Enter**. Periksa bahwa **Uji HID AKTIF** dan biarkan **ID USB** pada **Auto**. Tunggu indikator **M1** di layar mapper. Tekan Esc dua kali.
2. Di XMB cabut keyboard. Gunakan stik fisik untuk langsung membuka **Gamepad Test**. Permintaan hanya berlaku untuk aplikasi berikutnya dengan ID GMPADTEST. Aplikasi lain membatalkan permintaan.
3. Setelah **H1**, sambungkan keyboard dalam 25 detik. Jika H1 tidak terlihat, pasang keyboard sekitar 5 detik setelah layar Gamepad Test terbuka. Setelah uji, lihat **Hasil terakhir** di F9. Saat **H2** muncul, tahan W sekitar satu detik, lepas lalu coba A, S dan D. Periksa analog kiri kembali ke tengah saat tombol dilepas. Coba juga Ctrl, Shift dan Alt satu per satu. **H3** menandakan input sudah dikirim ke stik. Konfirmasi juga gerakan di layar.
4. Uji berakhir maksimal 45 detik setelah driver siap. Keluar dengan stik fisik. Jika keyboard belum berfungsi di XMB, sambungkan kembali setelah keluar. Restart PS3 untuk melepas plugin.

| Kode | Hasil uji |
| --- | --- |
| H1 | Driver terdaftar. Sambungkan keyboard sekarang. |
| H2 | Laporan keyboard 8 byte diterima. Coba WASD, Ctrl, Shift dan Alt. |
| H3 | Input sudah dikirim ke stik P1. |
| H4-A | Selama 25 detik layanan USB tidak memanggil driver untuk menawarkan perangkat. Coba ID USB jika sudah tahu VID dan PID keyboard. |
| H4-B | Deskripsi perangkat USB tidak lengkap atau tidak dapat dibaca. |
| H4-C | Hanya terlihat perangkat non-HID atau campuran. Bisa juga perangkat USB lain seperti flashdisk. |
| H4-D | Terlihat perangkat HID tanpa antarmuka Boot Keyboard yang cocok. |
| H4-E | Driver menemukan keyboard yang cocok, tetapi PS3 belum menyerahkannya. |
| H4-F | Antarmuka keyboard tidak dapat dikonfirmasi saat penyambungan. |
| H5 | Galat layanan USB. Catat delapan digit sesudahnya dan baris HID di log. |
| H6 | Perangkat dilepas. |
| H7 | Waktu uji habis. |
| H8 | Panjang laporan tidak cocok dengan format USB Boot Keyboard. |
| H9 | Uji dihentikan karena status menu, aplikasi atau P1 berubah. |

F8 menguji input dasar di Gamepad Test P1 dengan mapping tetap. WASD menggerakkan analog kiri, Ctrl menekan L3, Shift menekan Cross, dan Alt menekan D-pad bawah. Kedua sisi dapat diuji satu per satu. Pada pemakaian profil biasa, sisi kiri dan kanan tetap punya mapping terpisah.

Driver mencari USB Boot Keyboard di antara antarmuka HID, termasuk perangkat yang juga punya fungsi media atau mouse. Nomor antarmuka dan konfigurasi mengikuti perangkat. Driver mengabaikan perangkat campuran seperti keyboard dengan penyimpanan. Laporan dibaca melalui GET_REPORT. Log hanya memuat status dan jumlah pemeriksaan perangkat. Pengujian komputer dan RPCS3 menyimulasikan layanan USB. Penyerahan keyboard oleh Evilnat masih perlu diuji di konsol.

### Uji opsional dengan ID USB

Jika H4-A atau H4-E tetap muncul dan VID/PID keyboard sudah diketahui, buka lagi **F9 → F8**. Ketik empat digit VID lalu empat digit PID dalam heksadesimal tanpa spasi atau pemisah. Gunakan angka di baris atas dan huruf A sampai F. **Backspace** mengoreksi dan **Del** mengembalikan ke Auto. Tekan **Enter** lalu ikuti langkah Gamepad Test yang sama. Gunakan hanya ID keyboard milikmu.

Opsi ini meminta pendaftaran khusus pasangan VID/PID melalui layanan USB untuk satu uji. Pemeriksaan antarmuka tetap berlaku. PS3 dapat tetap menahan perangkat. Kosongkan ID jika belum tahu. Tidak ada perubahan firmware, konfigurasi webMAN atau daftar startup.

### Membandingkan dengan mode Hanya game dan uji USB

Untuk memeriksa perbedaan dengan mode lama, gunakan **F9 → F5 → Enter**. Pilih **HANYA GAME**, tunggu **M1** lalu tekan Esc dua kali. Mode ini melepas stik saat kembali ke XMB. Gamepad Test di P1 memakai **USB AUTO**. Setelah dua detik, uji W dengan menekan dan melepaskannya. Untuk mencoba pembacaan keyboard saja pada game berikutnya, gunakan **F9 → F7 → Enter**. Untuk kembali ke mode yang mencakup XMB, buka ulang F9 dan langsung tekan Enter.

USB AUTO mengenali modul tampilan yang sudah dimuat ketika tanda intersepsi aktif dan stabil satu detik. Tampilan baru atau munculnya keyboard layar dapat menjeda pengiriman di mode ini. Pada mode XMB + game, modul dialog biasa dan tanda intersepsi saja tidak memicu jeda. Jika ada masalah, catat kode dan baris USB dari log sebelum memuat ulang plugin.

| Kode | Arti |
| --- | --- |
| K0 | VSH tidak melihat port keyboard. Cek F4 di mapper. |
| K1 | Hanya game atau F6 menunggu tanda intersepsi hilang. Coba mode bawaan F9 → Enter. |
| K2 | Konfigurasi atau pembacaan bermasalah. Periksa kode galat di log. |
| K3 | Uji analog selesai dan mode keyboard siap diuji. |
| K4 | LDD menerima aksi hasil mapping. Periksa gerakan di layar untuk memastikan game menerimanya. |
| K5 | Belum ada tombol aktif saat pembacaan. Untuk keyboard USB kabel coba uji F8 di atas. |
| K6 | Ada tombol aktif, tetapi belum ada aksi yang dipetakan. Cek profil dan coba tombol lain. |
| K7 | Input dijeda berdasarkan status VSH. Catat seluruh pesan termasuk V dan I jika menu tertutup. |

Pada pesan hasil uji, **V** adalah gabungan kode heksadesimal modul yang dimuat (01 XMB, 02 OSK, 04 konfigurasi OSK, 08 dialog, 10 Explore). **I** ialah bit intersepsi keyboard. Misalnya V11 I1 berarti modul XMB dan Explore terdeteksi dengan bit intersepsi aktif. Jika status berubah setelah K7, plugin bisa memulai ulang waktu pengujian. Lepaskan tombol lalu coba W lagi saat muncul pemberitahuan USB lanjut.

USB AUTO dan F7 menggunakan API keyboard standar dan menonaktifkan mouse selama mode ini aktif. Plugin menetralkan stik saat data kosong tanpa modifier, keyboard dicabut atau menu sistem terdeteksi. PS3 dapat tetap memberikan data kosong selama game aktif. Tidak ada perubahan pada firmware atau pengambilalihan perangkat. Uji RPCS3 menggunakan input USB simulasi dan tidak memastikan akses di Evilnat.

**F9 → F6 → Enter** memilih uji analog otomatis satu kali khusus GMPADTEST di P1. Analog kanan bergerak ke kanan, ke tengah, ke kiri, lalu ke tengah. F6, F7 dan F8 saling menggantikan.

### Tombol PS dan port stik

- **Home** menjadi tombol PS pada kedua preset. Untuk mengganti, tekan **F1 → panah kiri → panah atas** dari baris Cross di kategori Semua, atau buka kategori **Tombol** dan pilih **PS (Menu)**. Tekan Enter, lepaskan, tekan tombol baru lalu F2. Jika Home sudah dipakai pada profil lama, tombol PS pada profil itu dibiarkan kosong sampai dipilih sendiri.
- **F5** mendaftarkan stik virtual di dalam mapper. Uji Shift kiri dan W, lalu tekan Home sebentar untuk menguji menu PS. Tutup menu dengan stik fisik bila perlu. Tanpa F5, diagram hanya menampilkan simulasi. **F4** menampilkan status P1 sampai P7 di dalam mapper. Nomor tersebut dapat berubah setelah membuka game. Keluar dengan Esc, lalu matikan F5 sebelum menguji plugin.
- Jika Gamepad Test hanya membaca P1, pindahkan stik fisik ke P2 **sebelum mengaktifkan plugin**, lewat [Settings → Accessory Settings → Reassign Controllers](https://manuals.playstation.net/document/en/ps3/3_10/settings/assign.html) di XMB. Cek notifikasi saat masuk. PS3 menentukan port, jadi P1 tidak dijamin. Plugin memeriksa perubahan port selama sesi tanpa mengambil alih stik lain.
- **K1** pada mode Hanya game berarti plugin menjeda pengiriman tombol, termasuk PS, selama akses keyboard dibatasi. Tutup menu PS atau dialog dengan stik fisik, lepas semua tombol dan tunggu pemberitahuan **Keyboard siap lagi**. Bila peringatan menetap, coba F5 di mapper secara terpisah dan kirim log plugin.
- **Port tak terbaca** berarti sistem menerima data netral melalui pengenal stik tetapi nomor port belum diketahui. Saat kode 80121102 muncul, mapper memeriksa port hingga 21 kali dengan jeda minimal 100 ms. Hanya plugin yang bisa menggunakan pengenal tanpa nomor port. Jika uji netral ikut gagal, plugin mencoba mendaftar ulang satu kali setelah pelepasan berhasil. Jika tetap gagal, simpan log sebelum memuat ulang.

## Uji aplikasi lengkap di lingkungan pengembangan

Untuk membangun paket uji, ikuti bagian build di bawah. Jangan gunakan Package Manager pada konsol yang bermasalah. Langkah berikut hanya berlaku pada lingkungan pengujian aplikasi lengkap yang telah terpasang.

1. Buka **PS3 K&M Mapper v1.33**. Tekan Shift kiri dan W untuk menguji Cross dan analog kiri. Profil yang pernah disimpan di v1.10 tetap berlaku. Untuk memilih preset baru, tekan **F1 → F3 → Enter → F2 → Esc**. Menyimpan preset memperbarui profil yang sedang dipilih.
2. Kosongkan P1 bila perlu. Buka **F9 → Enter** dari layar uji, atau tekan **Segitiga → X** pada stik fisik. Perintah ini menggunakan layanan webMAN MOD lokal pada PS3, dengan halaman VSH Plugins di PS3MAPI. Aplikasi memilih slot kosong dan memuat plugin untuk sesi ini. Tunggu **M1** pada layar F9.
3. Tekan **Esc** untuk kembali, lalu **Esc** sekali lagi untuk keluar ke XMB. Periksa X1 dan uji W atau S. Buka game PS3 dan tunggu notifikasi Title ID serta nomor stik. Coba navigasi menu game dengan keyboard terlebih dahulu. Di dalam game, tekan **F11** setiap kali berganti antara berjalan dan berkendara. Mapping tidak membaca status karakter di game.
4. Tekan **Ctrl kiri + Alt kiri + F10** untuk menjeda atau melanjutkan output di XMB dan game. Restart PS3 untuk menghentikan plugin sepenuhnya. Ulangi langkah aktivasi F9 setelah restart.

### Jika F9 gagal

Di browser PS3 buka `http://127.0.0.1/vshplugin.ps3mapi` saat webMAN MOD aktif. Periksa apakah `km_mapper.sprx` sudah ada. Jika belum, masukkan jalur berikut ke **slot VSH kosong** dan pilih **Load**.

```text
/dev_hdd0/game/KMUSB0001/USRDIR/km_mapper.sprx
```

Jika dimuat manual, buka lagi mapper dan gunakan F9 → Enter untuk mengaktifkan mode XMB dan game. Gunakan **Unload** hanya pada baris plugin ini untuk melepasnya. Aplikasi tidak mengubah `boot_plugins.txt` dan tidak perlu menyimpan daftar plugin ke startup. Saat webMAN atau layanan PS3MAPI tidak tersedia, editor serta pengujian lokal tetap berfungsi.

## Profil per game

Tekan **F10** atau **Select** pada layar uji. Pilih **Umum**, salah satu dari delapan ID terakhir, atau **Masukkan Title ID** untuk mengetik 9 karakter tanpa tanda hubung. Gunakan ID salinan game milikmu, karena wilayah dan edisi berbeda bisa memakai ID berbeda.

- Pilih kontrol dengan panah atas atau bawah. Tekan **Enter**, lepaskan, lalu tekan tombol keyboard atau klik mouse. Jika sudah dipakai, kedua fungsi bertukar tombol.
- **F2** menyimpan mode yang sedang dipilih. **F11** beralih ke mode lainnya. Simpan kedua mode secara terpisah jika ingin mengubah keduanya.
- Saat memulai game, plugin membaca profil Title ID itu. Bila tidak tersedia untuk mode tersebut, plugin memakai profil Umum, kemudian preset bawaan. Setiap sesi dimulai pada mode jalan kaki.
- Daftar ID terakhir disimpan di konsol. Profil lain tetap tersedia lewat ID manual. File di `/dev_hdd0/game/KMUSB0001/USRDIR/` memakai format KMP2 saat disimpan ulang. Format KMP1 dari v1.10 hingga v1.21 tetap dapat dibaca. Ada dua salinan bergantian per mode, termasuk `km_map0.bin` dan `km_map1.bin` dari v1.10. Contoh nama khusus adalah `km_BLES01807_map0.bin` dan `km_BLES01807_car0.bin`.

## Kontrol bawaan

| Input | Jalan kaki | Kendaraan |
| --- | --- | --- |
| Home | Tombol PS | Tombol PS |
| W / S | Maju / mundur | Gas / rem atau mundur |
| A / D | Kiri / kanan | Kemudi |
| Spasi | Lompat | Rem tangan |
| F | Masuk kendaraan | Keluar kendaraan |
| Shift kiri | Cross, lari | Cross |
| Ctrl kiri | L3, mengendap | — |
| R | Circle, isi ulang | Circle |
| Q | R1, berlindung | L1 |
| E | D-pad kanan | L3, klakson |
| Tab | L1, pilihan senjata | Square |
| Klik kanan / kiri | L2 / R2 | L1 / Cross |
| Z / X | L2 / R2 tanpa mouse | — |
| I J K L atau mouse | Analog kanan | Analog kanan |
| P / V / C | Start / Select / R3 | Start / Select / R3 |

Preset menerjemahkan input menjadi tombol PS3. Arti tombol tetap mengikuti pengaturan kontrol di game. Contohnya, jika game perlu menekan Cross berulang kali untuk berlari, tekan Shift berulang kali.

## Pintasan lainnya

| Fungsi | Keyboard | Stik fisik |
| --- | --- | --- |
| Edit dari layar uji | F1 | X |
| Pilih baris | Panah atas / bawah | D-pad atas / bawah |
| Ganti kategori | Panah kiri / kanan | L1 / R1 |
| Ubah baris | Enter | X |
| Pilih Ctrl, Shift atau Alt dari Edit | F4 | R3 |
| Hapus keyboard / klik mouse | Del / Backspace | — |
| Simpan | F2 | Segitiga |
| Terapkan preset mode aktif | F3 lalu Enter | Kotak lalu X |
| Batal atau kembali | Esc | Lingkaran |
| Lihat input USB dan port stik dari layar utama | F4 | — |
| Uji LDD di dalam aplikasi | F5 | Start |
| Keluar | Esc | PS → Quit Game |

Pada layar Edit, **- / +** mengatur sensitivitas, **F6** membalik sumbu Y, **F7 / F8** mengatur deadzone, dan **F9** memilih analog tujuan mouse. Untuk memasang Esc tekan F12 pada baris yang dituju. Jika tombol pintasan sudah dipetakan, tahan Ctrl kiri dan Alt kiri bersama pintasan pada layar uji. Jika F11 dipetakan di salah satu mode, gunakan Ctrl kiri + Alt kiri + F11 untuk berganti mode dalam game.

## Diagnosis plugin

- Periksa `/dev_hdd0/tmp/km_mapper.log` setelah menguji. Berkas ini mencatat pemuatan, Title ID, nomor port, status USB dan penerimaan laporan pertama oleh LDD. Isi tombol dan koordinat mouse tidak direkam.
- **Keyboard intercepted=1** menunjukkan tanda intersepsi. Mode XMB + game tetap meminta laporan. Periksa jumlah pembacaan, galat dan laporan tombol aktif pada baris **USB XMB**, **USB XMB+GAME**, **USB F7** atau **USB AUTO**. **First mapped report accepted by LDD** menunjukkan API menerima data. Game masih bisa mengabaikan stik virtual atau hanya menerima port tertentu.
- Jika game tidak merespons, catat Title ID, versi Evilnat, nomor P1/P2 yang tampil dan log. Coba dengan stik fisik dipindah dari port 1 bila dibutuhkan. F5 di editor hanya menguji input lokal.
- Plugin menggunakan metadata antarmuka XMB `game_plugin` dan API input PSL1GHT. Aplikasi tidak memasang modul ke proses game dan tidak mengubah berkas game. PS1, PS2 dan PSP berada di luar cakupan versi ini.

Referensi teknis mencakup [PSL1GHT VSH](https://github.com/ps3dev/PSL1GHT/blob/280ed5d20a98c9b212e9a0a9c8f006ff1d9f18ca/PRX.md), [antarmuka gameInfo](https://github.com/aldostools/webMAN-MOD/blob/master/vsh/game_plugin.h) dan [perintah webMAN MOD](https://github.com/aldostools/webMAN-MOD/wiki/Web-Commands).

## Uji HID portabel v1.33 tanpa memasang PKG

Jika pemasangan v1.27 gagal, biarkan versi yang ada tetap terpasang. Modul terpisah **KM-HID-v1.33.sprx** menguji WASD, Ctrl, Shift dan Alt di Gamepad Test P1 sekali saja. Modul ini tidak membuka file, menyimpan log atau mengubah profil. Hasilnya ditampilkan di layar. Dukungan USB di konsol masih perlu dikonfirmasi. Gunakan stik fisik untuk navigasi.

1. Mulai dari XMB dengan webMAN MOD yang sudah aktif. Jangan jalankan mapper, F9 atau plugin mapper lama bersamaan dengan tes ini. Biarkan keyboard terlepas. Pindahkan stik fisik ke P2.
2. Salin **KM-HID-v1.33.sprx** ke direktori utama flashdisk FAT32. Sambungkan flashdisk ke port USB 0 atau 1 dan biarkan tetap terpasang selama uji.
3. Tahan **SELECT** sekitar tiga detik di XMB. Gunakan **R1** sampai halaman **Plugins Manager** di VSH Menu. Sorot berkas tersebut dan tekan **X** sekali hanya jika opsinya **Load**. Jangan tekan **START** karena dapat menulis daftar plugin saat boot. Bila menu atau berkas tidak ada, hentikan langkah ini dan catat tampilan yang muncul.
4. Tunggu **KM HID v1.33 siap**. Buka **Gamepad Test** dalam dua menit. Hanya aplikasi ini yang boleh dibuka. Jika P1 tidak tersedia atau judul berbeda, tes dibatalkan.
5. Pasang keyboard USB saat **H1** (batas 25 detik), lalu uji WASD, Ctrl, Shift dan Alt pada **H2**. Saat **H3** periksa analog kiri. W harus mengarah ke atas dan kembali netral saat dilepas. Lihat tabel kode H di atas. Pengujian berhenti maksimal 45 detik setelah H1, saat menu PS terdeteksi atau saat keluar dari Gamepad Test.
6. Modul tetap termuat tanpa menjalankan uji lagi. Restart PS3 secara normal untuk melepasnya. Jangan menyimpan modul ini ke daftar startup.

Referensi [VSH Menu](https://github.com/aldostools/webMAN-MOD/wiki/Integrated-Plugins-%26-Tools) dan [kode Plugins Manager webMAN MOD](https://github.com/aldostools/webMAN-MOD/blob/master/_Projects_/vsh_menu/main.c).

## Jika aplikasi kembali ke XMB

Periksa bagian terakhir dari `km_phase1.log`. Aplikasi menambahkan catatan mulai dari penanda `=== KM Mapper v1.33 [1] main ===` ke lokasi yang bisa ditulis saat startup.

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

Sediakan GCC, Make, curl, tar, sha256sum dan Python 3. Skrip memverifikasi SHA-256 arsip PS3DEV nightly-2026-12-18 lalu menyimpannya di `~/.cache/kmusb`. SDK ini menyertakan runtime PRX, libvsh dan make_sprx. Jika sudah memiliki SDK, atur `PS3DEV` dan `PSL1GHT` ke lokasi instalasinya. Untuk memaksa penggunaan SDK proyek, jalankan `env -u PS3DEV -u PSL1GHT bash build_ubuntu.sh --test`.

Hasil utama GitHub Actions adalah KM-LIVE. Paket lengkap untuk emulator hanya diterbitkan pada pemicu manual dengan opsi emulator_artifacts. Saat build, tests/check_release.py membandingkan daftar berkas, metadata, ukuran dan isi paket dengan hasil kompilasi. Pengujian ini tidak mendeteksi kesalahan penyalinan ke flashdisk.

GitHub Actions menyediakan artefak KM-HID terpisah. Modul portabel dibuat di `phase1_usb_tester/build/KM-HID-v1.33.sprx`. Build memeriksa struktur modul dan menolak impor sistem berkas di modul portabel.

Nomor rilis ditentukan oleh KM_MAJOR dan KM_MINOR di `include/diagnostics.h`. File keluaran berada di `phase1_usb_tester/`. Gunakan `sha256sum -c SHA256SUMS` untuk memeriksa PKG dan SELF. File SELF terpisah tidak diperlukan untuk instalasi PKG.

Bila variabel `FRAMES` berisi lokasi absolut direktori yang sudah ada saat menjalankan pengujian, simulator juga menulis beberapa tampilan aplikasi dalam format PPM. Masker teks sudah tersedia di `include/glyphs.h`. Sumber pembuatnya ada di `tools/glyphs.py` dan lisensi font di `data/USRDIR/FONT-LICENSE.txt`.

## Uji dengan GamePad Test di RPCS3

Uji opsional ini menggunakan kode sumber [GamePad Test buatan Zar](https://github.com/ErikPshat/GamePad-Test/tree/57c0eca7993b0e748d6248fceeefd372c55e8e78). Dengan PS3DEV dan PATH toolchain aktif, jalankan perintah berikut dari direktori induk repository lokal.

```bash
git clone https://github.com/ErikPshat/GamePad-Test.git GamePad-Test
git -C GamePad-Test checkout --detach 57c0eca7993b0e748d6248fceeefd372c55e8e78
bash fgd/phase1_usb_tester/tests/gamepad_test.sh GamePad-Test
bash fgd/phase1_usb_tester/tests/gamepad_test.sh GamePad-Test --live
```

Di RPCS3, kosongkan P1 dengan memilih handler **Null**. Jalankan `phase1_usb_tester/build/gamepad-test/test.self` atau `phase1_usb_tester/build/gamepad-live/test.self` untuk mode USB dan baca `/dev_hdd0/tmp/gpad.log` di HDD virtual emulator. P1 yang sudah dipakai akan menghasilkan pesan tersendiri. Jangan memasang SELF uji ini sebagai plugin atau menimpa EBOOT konsol.

Program uji menjalankan loop GamePad Test dan pemanggilan asli `ps3pad_read`. Uji memasok laporan keyboard dan layanan USB simulasi, menjalankan mapper dalam proses yang sama, dan menggunakan API LDD serta pembacaan stik RPCS3. Uji mencakup 60 kondisi selama 360 frame. Simulasi XMB dan game memakai stik P1 yang sama dengan tanda intersepsi aktif dan status menu yang berubah. Dua kelompok lain menguji RAW dan F8 HID secara terpisah. Pada uji USB, Shift, Alt dan Ctrl kanan diuji langsung dengan preset standar, lalu pengujian memeriksa penghentian lewat F12. Pada aplikasi lengkap, profil sisi kanan diatur secara eksplisit. Hasil tidak mengonfirmasi akses lintas proses VSH pada Evilnat. Berkas GamePad Test dan asetnya tidak ikut dalam PKG mapper.

## Catatan startup

Pada SDK ini, konstruktor `init_metalock` milik newlib dan `__glob_file_init` milik PSL1GHT menggunakan prioritas yang sama. Linker harus menempatkan kode dari `-lrt -llv2` sebelum libc agar inisialisasi kunci terjadi lebih dahulu ketika daftar konstruktor dijalankan dari belakang. Urutan yang salah dapat menghentikan proses sebelum log pertama dibuat.

Skrip build memeriksa urutan tersebut pada ELF. Opsi `--test` juga menjalankan simulasi input, tampilan dan kondisi gagal di komputer dengan AddressSanitizer dan UndefinedBehaviorSanitizer. Pengujian perangkat fisik tetap diperlukan untuk memastikan kompatibilitas CFW, output TV dan perangkat USB tertentu.

Build menguji struktur plugin dengan `prxgen check`. Untuk simulasi di RPCS3, `build/test-session.self` adalah program uji terpisah. Program ini menyimulasikan judul dan perangkat USB, lalu memeriksa laporan stik melalui API pad emulator. Pengujian ini tidak menjalankan XMB Evilnat atau game komersial.
