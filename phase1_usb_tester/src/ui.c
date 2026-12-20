#include "app.h"
#include "diagnostics.h"
#include "paint.h"
#include <stdio.h>
#include <string.h>

#define ROWS 12
#define GLOW 0xFF0F394E
#define LINE 0xFF23384F

static const char *const categories[] = {"Semua", "Analog", "D-pad", "Tombol"};
static const char *const clicks[] = {"-", "Klik kiri", "Klik kanan", "Klik tengah",
                                     "Mouse 4", "Mouse 5", "Mouse 6", "Mouse 7", "Mouse 8"};
static const char *const targets[] = {"Analog kanan", "Analog kiri", "Nonaktif"};

static int changed(const App *a) {
    return memcmp(&a->profile, &a->saved, sizeof(a->saved)) != 0;
}

static void device(int x, const char *name, int error, int port) {
    uint32_t c = error ? RED : port >= 0 ? GREEN : MUTED;
    disc(x, 45, 5, c, c);
    if (error) label(x+14, 36, 17, RED, "%s gagal", name);
    else if (port < 0) label(x+14, 36, 17, MUTED, "%s --", name);
    else label(x+14, 36, 17, INK, "%s %d", name, port+1);
}

static void header(const VideoContext *v, const App *a, const Inputs *in) {
    rect(0, 0, 1280, 720, BG);
    for (int x = 0; x < 1280; x += 36) rect(x, 75, 1, 554, 0xFF101F30);
    for (int y = 75; y < 629; y += 36) rect(0, y, 1280, 1, 0xFF101F30);
    panel(0, 0, 1280, 74, 0, 0xFF102032, BG);
    rect(42, 32, 5, 26, BLUE);
    label(59, 30, 27, BLUE, "PS3 K&M MAPPER");
    label(307, 36, 17, MUTED, "v" KM_VERSION);
    if (!a) label(375, 36, 17, MUTED, "%u x %u", v->width, v->height);
    rect(44, 73, 1192, 1, EDGE);
    rect(44, 73, 182, 2, BLUE);
    if (!a) {
        label(54, 108, 21, BLUE, "Menyiapkan perangkat USB...");
        return;
    }
    label(377, 28, 18, BLUE, "%s   /   %s", a->title[0] ? a->title : "Umum",
          a->driving ? "Kendaraan" : "Jalan kaki");
    label(377, 49, 15, changed(a) ? GOLD : MUTED, "%s", changed(a) ? "Belum disimpan" :
          a->dedicated ? "Profil tersimpan" : a->title[0] ? "Mengikuti Umum" : "Preset GTA V PC");
    device(762, "Keyboard", in->kb_init, in->kb_port);
    device(923, "Mouse", in->mouse_init, in->mouse_port);
    device(1063, "Stik fisik", in->pad_init, in->pad_port);
}

static void frame(int x, int y, int w, int h) {
    panel(x, y, w, h, 12, EDGE, EDGE);
    panel(x+2, y+2, w-4, h-4, 10, PANEL, 0xFF0C1726);
    panel(x+2, y+2, w-4, 47, 10, HEAD, HEAD);
    rect(x+2, y+30, w-4, 19, HEAD);
    rect(x+2, y+48, w-4, 1, EDGE);
}

static void modifier_picker(const App *a) {
    frame(44, 92, 542, 521);
    label(65, 106, 20, BLUE, "PILIH TOMBOL KEYBOARD");
    label(72, 168, 18, MUTED, "Kontrol stik");
    label(72, 201, 25, INK, "%s", action_name[a->selected]);
    const char *const names[] = { "Ctrl", "Shift", "Alt" };
    for (int side = 0; side < 2; ++side) {
        int x = 72 + side*250;
        centered(x+117, 265, 19, MUTED, side ? "Kanan" : "Kiri");
        for (int row = 0; row < 3; ++row) {
            int y = 301 + row*70;
            int focus = a->modifier == KEY_CTRL + 4*side + row;
            panel(x, y, 235, 56, 8, focus ? BLUE : EDGE, focus ? BLUE : EDGE);
            panel(x+2, y+2, 231, 52, 6, focus ? GLOW : HEAD, focus ? GLOW : HEAD);
            centered(x+117, y+16, 21, focus ? BLUE : INK, names[row]);
        }
    }
    label(72, 548, 18, MUTED, "Pilih dengan panah tanpa menekan Ctrl, Shift atau Alt.");
}

static void overview(const App *a) {
    if (a->screen == MODIFIER) { modifier_picker(a); return; }
    frame(44, 92, 542, 521);
    label(65, 106, 20, INK, "DUALSHOCK 3");
    uint32_t color = a->screen == LIVE ? GREEN : a->screen == CAPTURE ? GOLD : BLUE;
    const char *status = a->screen == LIVE ? "Uji input" :
                         a->screen == CAPTURE ? "Menunggu input" : "Edit mapping";
    label(563-text_width(status,18), 106, 18, color, "%s", status);
    draw_controller(a);
    const Profile *p = &a->profile;
    panel(63, 479, 504, 115, 7, HEAD, 0xFF15243A);
    label(80, 492, 17, BLUE, "PENGATURAN MOUSE");
    label(80, 522, 17, INK, "Sensitivitas   %u", p->gain);
    label(322, 522, 17, INK, "Deadzone   %u", p->deadzone);
    label(80, 557, 17, INK, "Y   %s", p->invert ? "Terbalik" : "Normal");
    label(322, 557, 17, INK, "%s", targets[p->mouse_target]);
    label(237, 522, 16, MUTED, "- / +");
    label(237, 557, 16, MUTED, "F6");
    label(486, 522, 16, MUTED, "F7 / F8");
    label(491, 557, 16, MUTED, "F9");
}

static void table(const App *a) {
    frame(606, 92, 630, 521);
    int editing = a->screen != LIVE;
    int group = editing ? a->category : ALL;
    int start = category_start[group], n = category_size[group];
    int active = a->selected;
    if (!editing) {
        active = -1;
        for (int i = 0; i < ACTIONS; ++i) {
            if (a->pad.down[i]) { active = i; break; }
        }
        if (active < 0 && (a->pad.rx != 128 || a->pad.ry != 128)) active = RS_UP;
        if (active < 0 && (a->pad.lx != 128 || a->pad.ly != 128)) active = LS_UP;
    }
    int first = active - start - ROWS/2;
    if (first > n - ROWS) first = n-ROWS;
    if (first < 0) first = 0;
    for (int i = 0; i < CATEGORIES; ++i) {
        int x = 624+i*121;
        centered(x+48, 106, 19, i == group ? BLUE : MUTED, categories[i]);
        if (i == group) rect(x, 137, 96, 3, BLUE);
    }
    if (editing) label(1147, 107, 16, MUTED, "%02d / %02d", active-start+1, n);
    else label(1147, 107, 16, GREEN, "LIVE");
    rect(625, 155, 591, 32, HEAD);
    label(646, 162, 17, MUTED, "Kontrol stik");
    label(882, 162, 17, MUTED, "Keyboard");
    label(1044, 162, 17, MUTED, "Mouse");
    for (int row = 0; row < ROWS && row+first < n; ++row) {
        int i = start + first + row, y = 191 + 33*row;
        int focus = editing && i == active;
        int on = !editing && a->pad.down[i];
        int target = a->profile.mouse_target == 0 ? RS_UP : LS_UP;
        int uses_mouse = i >= target && i < target+4 && a->profile.mouse_target != 2;
        if (uses_mouse && !editing) {
            int x = target == LS_UP ? a->pad.lx : a->pad.rx;
            int y_pos = target == LS_UP ? a->pad.ly : a->pad.ry;
            int dir = i - target;
            on |= dir == 0 ? y_pos < 128 : dir == 1 ? x < 128 :
                  dir == 2 ? y_pos > 128 : x > 128;
        }
        uint32_t accent = on ? GREEN : a->screen == CAPTURE ? GOLD : BLUE;
        if (focus || on) {
            panel(624, y, 591, 32, 6, accent, accent);
            panel(626, y+2, 587, 28, 4, on ? 0xFF154136 : GLOW, GLOW);
        } else {
            if (row%2) rect(625, y, 590, 32, 0xFF142234);
            rect(625, y+32, 590, 1, LINE);
        }
        disc(641, y+16, 3, focus || on ? accent : EDGE, focus || on ? accent : EDGE);
        label(655, y+6, 19, focus || on ? accent : INK, "%s", action_name[i]);
        label(842, y+6, 18, focus || on ? accent : MUTED, ">");
        char key[8];
        if (focus && a->screen == CAPTURE) label(882, y+6, 18, GOLD, "Tekan tombol atau klik mouse...");
        else {
            label(882, y+6, 18, focus || on ? accent : INK, "%s", key_name(a->profile.key[i],key));
            unsigned mouse = a->profile.mouse[i];
            if (uses_mouse && !mouse) label(1044, y+6, 18, BLUE, "Gerakan");
            else label(1044, y+6, 18, mouse ? BLUE : MUTED, "%s%s", clicks[mouse], uses_mouse ? " + arah" : "");
        }
    }
    if (n > ROWS) {
        rect(1223, 191, 3, 395, LINE);
        rect(1223, 191+first*395/n, 3, ROWS*395/n, BLUE);
    }
}

static void usb(const Inputs *in) {
    frame(44, 92, 542, 278);
    frame(606, 92, 630, 278);
    label(68, 106, 20, BLUE, "KEYBOARD USB");
    label(630, 106, 20, BLUE, "MOUSE USB");
    if (in->kb_init) label(68, 176, 20, RED, "INIT ERROR   0x%08X", (unsigned)in->kb_init);
    else if (in->kb_port < 0) label(68, 176, 20, MUTED, "Belum terhubung");
    else if (!in->kb_mode_ok) label(68, 176, 20, RED, "RAW / PACKET gagal");
    else label(68, 176, 20, INK, "Terakhir    %s", in->last_key);
    for (int side = 0; side < 2; ++side) {
        unsigned bits = (in->modifiers >> (side * 4)) & 7;
        label(68, 222 + side*45, 19, bits ? GREEN : INK,
              "%s     Ctrl %d     Shift %d     Alt %d", side ? "Kanan" : "Kiri",
              !!(bits & 1), !!(bits & 2), !!(bits & 4));
    }
    label(68, 331, 18, MUTED, "Paket %u  Mod %u  Mask %02X  Akhir %02X",
          in->kb_packets, in->mod_changes, in->modifiers, in->last_modifiers);
    if (in->mouse_init) label(630, 176, 20, RED, "INIT ERROR   0x%08X", (unsigned)in->mouse_init);
    else if (in->mouse_port < 0) label(630, 176, 20, MUTED, "Belum terhubung");
    else label(630, 176, 20, INK, "Kiri %d     Kanan %d     Tengah %d     Mask 0x%02X",
               in->buttons & 1, (in->buttons >> 1)&1, (in->buttons >> 2)&1, in->buttons);
    label(630, 227, 20, INK, "Delta   X %+d     Y %+d     Roda %+d", in->dx, in->dy, in->wheel);
    label(630, 279, 20, INK, "Total   X %+lld     Y %+lld     Roda %+lld",
          (long long)in->total_x, (long long)in->total_y, (long long)in->total_wheel);
    label(630, 331, 20, MUTED, "Paket    %u", in->mouse_packets);
    frame(44, 389, 1192, 224);
    label(68, 403, 20, BLUE, "PORT STIK DI APLIKASI INI");
    for (int i = 0; i < 7; ++i) {
        int x = 150 + 163*i;
        int ldd = in->virtual_pads & (1u << i);
        int used = in->connected_pads & (1u << i);
        uint32_t color = ldd ? GREEN : used ? BLUE : MUTED;
        char port[] = { 'P', '1'+i, 0 };
        centered(x, 462, 21, color, port);
        centered(x, 496, 17, color, !in->ports_valid ? "--" : ldd ? "Virtual" : used ? "Terhubung" : "Kosong");
    }
    label(68, 555, 18, INK, "Uji stik virtual lewat F5 di layar utama. Nomor port bisa berubah saat game dibuka.");
    label(46, 645, 19, INK, "F4 / Esc / O     Kembali ke mapping");
}

static void live_status(const App *a, const Inputs *in) {
    const VirtualPad *v = &a->output;
    if (a->paused) label(48, 633, 18, GOLD, "Jeda selama menu sistem terbuka");
    else if (a->wait_release) label(48, 633, 18, GOLD, "Lepaskan semua tombol untuk melanjutkan");
    else if (in->kb_init) label(48, 633, 18, RED, "Keyboard INIT ERROR   0x%08X", (unsigned)in->kb_init);
    else if (in->kb_port >= 0 && !in->kb_mode_ok) label(48, 633, 18, RED, "RAW / PACKET gagal. Sambungkan ulang keyboard.");
    else if (v->failed) label(48, 633, 18, RED, "LDD %s 0x%08X   F5 coba lagi", v->failed, v->error);
    else if (v->initialized && !v->ready) label(48, 633, 18, GOLD, "Menunggu port stik virtual...   F5 batal");
    else if (v->read_error) label(48, 633, 18, RED, "LDD P%d   Gagal baca 0x%08X", v->port+1, v->read_error);
    else if (v->ready && a->pad.down[PS_BUTTON])
        label(48, 633, 18, BLUE, "Stik virtual P%d    Tombol PS dikirim", v->port+1);
    else if (v->port >= 0)
        label(48, 633, 18, v->verified ? GREEN : GOLD, "Stik virtual P%d    %s", v->port+1,
              v->verified ? "Input terbaca" : "Tahan tombol untuk uji baca");
    else if (in->mouse_init) label(48, 633, 18, RED, "Mouse INIT ERROR   0x%08X", (unsigned)in->mouse_init);
    else if (a->notice) label(48, 633, 18, GOLD, "%s", a->notice);
    else if (in->kb_port < 0) label(48, 633, 18, GOLD, "Sambungkan keyboard untuk mengatur tombol");
    else label(48, 633, 18, BLUE, "Mode lokal    F5 untuk menguji stik virtual dan tombol PS.");
    if (memchr(a->profile.key, 0x42, ACTIONS) || memchr(a->profile.key, 0x43, ACTIONS) ||
        memchr(a->profile.key, 0x44, ACTIONS) || memchr(a->profile.key, 0x3a, ACTIONS) || memchr(a->profile.key, 0x3d, ACTIONS) ||
        memchr(a->profile.key, 0x3e, ACTIONS) || memchr(a->profile.key, 0x29, ACTIONS))
        label(776, 633, 17, GOLD, "Pintasan yang dipetakan perlu Ctrl + Alt");
    label(48, 667, 18, INK, "F1 / X  Edit      F4  USB      F5  %s stik      F9  Plugin game      F10  Profil      F11  Ganti mode      Esc  Keluar",
          v->initialized ? "Stop" : "Uji");
}

static void controls(const App *a, const Inputs *in) {
    if (a->screen == CAPTURE) {
        label(48, 633, 19, GOLD, "%s     %s", action_name[a->selected],
              a->wait_release ? "Lepaskan semua tombol..." :
              in->char_mode ? "Tekan satu tombol atau klik mouse.    RAW / EVENT" :
              "Tekan satu tombol atau klik mouse.    RAW / PACKET");
        label(48, 667, 18, INK, "Ctrl, Shift atau Alt belum terbaca?    R3 atau Esc lalu F4 untuk memilih manual.       Esc / O  Batal");
    } else if (a->screen == MODIFIER) {
        label(48, 633, 19, BLUE, "Panah / D-pad    Pilih tombol dan sisi         Enter / X    Pasang         Esc / O    Batal");
        label(48, 667, 18, INK, "Tombol yang sudah dipakai akan ditukar. Simpan perubahan di layar Edit dengan F2.");
    } else if (a->screen == RESET) {
        label(48, 633, 19, GOLD, "Kembalikan semua pengaturan ke bawaan?");
        label(48, 667, 18, INK, "Enter / X    Ya             Esc / O    Batal");
    } else if (a->screen == QUIT) {
        label(48, 633, 19, GOLD, "Perubahan belum disimpan.");
        label(48, 667, 18, INK, "F2 / Segitiga    Simpan dan keluar          Del    Keluar tanpa menyimpan          Esc / O    Batal");
    } else {
        if (a->notice) label(48, 633, 18, GOLD, "%s", a->notice);
        else if (a->swapped >= 0) label(48, 633, 18, GOLD, "Ditukar dengan %s", action_name[a->swapped]);
        else label(48, 633, 18, BLUE, "Atas / bawah  Pilih     Kiri / kanan  Kategori     F4 / R3  Ctrl, Shift, Alt     Del  Hapus key     Bksp  Hapus klik");
        label(48, 667, 18, INK, "Enter / X  Ubah      F2 / Segitiga  Simpan      F3 / Kotak  GTA V PC      F10  Profil      F11  Mode      Esc / O  Kembali");
    }
}

static void game_screen(const App *a) {
    frame(44, 92, 542, 521);
    frame(606, 92, 630, 521);
    label(65, 106, 20, BLUE, "PROFIL GAME");
    label(631, 106, 20, INK, "CARA KERJA");
    if (a->screen == TYPE_ID) {
        label(72, 192, 21, INK, "Masukkan Title ID game");
        panel(72, 244, 478, 65, 8, GLOW, GLOW);
        label(96, 258, 32, BLUE, "%s%s", a->typed, strlen(a->typed) < 9 ? "_" : "");
        label(72, 344, 18, MUTED, "9 karakter tanpa spasi atau tanda hubung.");
        label(72, 380, 18, MUTED, "Backspace menghapus satu karakter.");
    } else {
        for (int i = 0; i < a->game_count+2; ++i) {
            int y = 154 + i*44;
            int focus = i == a->game_row;
            const char *name = i == 0 ? "Umum" : i == 1 ? "+ Masukkan Title ID" : a->games.ids[i-2];
            panel(64, y, 502, 38, 5, focus ? GLOW : HEAD, focus ? GLOW : HEAD);
            if (focus) rect(64, y+1, 4, 36, BLUE);
            label(81, y+8, 20, focus ? BLUE : INK, "%s", name);
            if (i == 2) label(461, y+9, 16, MUTED, "Terakhir");
        }
    }
    label(631, 172, 21, BLUE, "Profil otomatis");
    label(631, 210, 18, INK, "Plugin memilih profil sesuai Title ID game yang dibuka.");
    label(631, 240, 18, INK, "Jika belum dibuat, kontrol mengikuti profil Umum.");
    label(631, 289, 18, MUTED, "Setelah bermain dengan plugin, buka F10 untuk melihat");
    label(631, 316, 18, MUTED, "8 ID terakhir. Profil lain tetap bisa dibuka lewat ID.");
    label(631, 375, 21, BLUE, "Preset GTA V PC");
    label(631, 415, 18, INK, "F3 memulihkan preset. F2 menyimpan mode yang aktif.");
    label(631, 445, 18, INK, "F11 berganti antara jalan kaki dan kendaraan.");
    label(631, 488, 18, MUTED, "W / S    Maju dan mundur  atau  gas dan rem");
    label(631, 520, 18, MUTED, "Spasi    Lompat  atau  rem tangan");
    label(631, 552, 18, MUTED, "F    Masuk dan keluar kendaraan");
    if (a->notice) label(48, 632, 18, GOLD, "%s", a->notice);
    label(48, 666, 18, INK, "Panah    Pilih        Enter / X    Buka profil        Esc / O    Kembali");
}

static void launch_screen(const App *a) {
    frame(44, 92, 1192, 521);
    label(67, 106, 20, BLUE, "PLUGIN GAME    /    webMAN MOD");
    label(76, 164, 25, INK, "Aktifkan plugin v" KM_VERSION " untuk sesi PS3 ini?");
    if (a->webman_status && !a->confirmed && !a->ping)
        label(76, 210, 18, GOLD, "Status awal     %s", a->webman_status);
    else if (a->last_result[0] && !a->webman_status)
        label(76, 210, 18, BLUE, "Hasil terakhir     %.65s", a->last_result);
    else label(76, 210, 19, MUTED, "webMAN MOD memuat plugin untuk satu sesi. Restart PS3 untuk melepasnya.");
    int live = a->launch_mode == KM_LIVE_ARMED;
    label(76, 258, 21, live ? GREEN : BLUE, "%s", live ? "XMB + MENU PS + GAME" :
          !a->launch_mode ? "HANYA GAME" : "UJI SATU SESI");
    label(76, 296, 19, INK, "Agar mapper mendapat P1, pindahkan stik fisik ke P2 sebelum mengaktifkan plugin.");
    label(76, 329, 18, MUTED, "Settings  >  Accessory Settings  >  Reassign Controllers");
    int analog = a->launch_mode == KM_TEST_ARMED;
    int usb = a->launch_mode == KM_USB_ARMED;
    int hid = a->launch_mode == KM_HID_ARMED;
    label(76, 380, 18, BLUE, "%s", !a->launch_mode ? "F5   XMB + game" : "F5   Hanya game");
    label(328, 380, 18, analog ? GOLD : BLUE, "F6 / Kotak   Analog   %s", analog ? "AKTIF" : "");
    label(642, 380, 18, usb ? GOLD : BLUE, "F7   USB game   %s", usb ? "AKTIF" : "");
    label(930, 380, 18, hid ? GOLD : BLUE, "F8   Uji HID   %s", hid ? "AKTIF" : "");
    label(76, 423, 19, INK, "%s", live ?
          "Profil Umum di XMB. Profil game dipilih otomatis. Ctrl + Alt + F10 untuk jeda atau lanjut." :
          hid ?
          "Gamepad Test P1 saja. Uji WASD, Ctrl, Shift dan Alt selama 45 detik. Siapkan stik fisik." :
          usb ? "Khusus game berikutnya. Coba baca keyboard saat K1. Mouse dinonaktifkan." :
          analog ? "Khusus Gamepad Test di P1. Analog kanan bergerak ke kanan, ke kiri, lalu ke tengah." :
          "Gamepad Test P1 memakai USB AUTO. Pilih F8 untuk mencoba HID jika muncul K5.");
    label(76, 460, 18, MUTED, "%s", live ?
          "Tunggu M1, tekan Esc dua kali. Saat X1 muncul di XMB, coba W dan S satu per satu." :
          hid ?
          "Tunggu M1, tekan Esc dua kali, lepas keyboard. Buka Gamepad Test. Pasang saat H1." :
          "Setelah muncul M1 di sini, tekan Esc dua kali. Buka aplikasi yang akan diuji.");
    int incomplete = hid && a->usb_id[0] && strlen(a->usb_id) < 8;
    if (hid) {
        label(76, 498, 17, a->usb_id[0] ? GOLD : BLUE, "ID USB opsional    %s",
              a->usb_id[0] ? a->usb_id : "Auto");
        label(440, 498, 17, MUTED, "Ketik 4 digit VID lalu 4 digit PID     Bksp  Koreksi     Del  Auto");
    }
    panel(72, 535, 1136, 60, 6, GLOW, GLOW);
    label(95, 553, 20, a->confirmed ? GREEN : a->notice || incomplete ? GOLD : INK, "%s", a->notice ? a->notice :
          incomplete ? "Lengkapi 8 digit ID (0-9, A-F) atau tekan Del untuk Auto." :
          live ? "Enter / X    Aktifkan di XMB, menu PS dan game" :
          hid ? "Enter / X    Uji HID sekali di Gamepad Test" :
          usb ? "Enter / X    Coba keyboard USB untuk satu game" :
          analog ? "Enter / X    Aktifkan plugin dan uji analog" : "Enter / X    Aktifkan plugin");
    if (a->ping) label(48, 644, 19, GOLD, "M0 | Tunggu jawaban plugin hingga 8 detik. Lanjut setelah muncul M1.");
    else if (a->confirmed && hid) label(48, 644, 19, GREEN, "Di XMB lepas keyboard. Pasang saat H1. Jika tidak ada kode, buka lagi F9 untuk melihat hasil.");
    else label(48, 644, 19, INK, "Esc / O    Kembali");
}

void draw(VideoContext *v, const App *a, const Inputs *in) {
    paint_begin(v);
    header(v, a, in);
    if (a) {
        if (a->screen == PROFILES || a->screen == TYPE_ID) game_screen(a);
        else if (a->screen == LAUNCH) launch_screen(a);
        else if (a->screen == USB) usb(in);
        else {
            overview(a);
            table(a);
            if (a->screen == LIVE) live_status(a, in);
            else controls(a, in);
        }
    }
    paint_end(v);
}
