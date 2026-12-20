"""Exercise startup, failed SDK calls and input events, one process per case."""
from pathlib import Path
import os
import subprocess

errors = {
    "callback": "sysUtilRegisterCallback",
    "state": "videoGetState", "busy": "videoGetState", "resolution": "videoGetResolution",
    "reject": "videoConfigure", "rsx": "rsxInit", "null-context": "rsxInit",
    "memory": "rsxMemalign", "offset": "rsxAddressToOffset", "buffer": "gcmSetDisplayBuffer",
    "flip": "gcmSetFlip", "late-flip": "gcmSetFlip", "stuck": "flip timeout",
    "dialog-timeout": "gcmSetDisplayBuffer",
}
success = {
    "normal": "state 1 X1 L31 R21 L0,128 R168,112", "empty": "1 Keyboard --",
    "long": "flip 120", "two": "1 Keyboard 1", "unplug": "2 Mouse --",
    "bad-count": "state 1 X0 L30 R21 L128,128", "mode-error": "RAW / PACKET gagal",
    "sd": "720 x 480", "fullhd": "1920 x 1080", "fallback": "720 x 480",
    "retry": "1280 x 720", "negative": "state 1 X0 L30 R21 L128,128", "no-log": "Mode lokal",
    "kb-error": "INIT ERROR   0xFFFFFFE1", "mouse-error": "INIT ERROR   0xFFFFFFE0",
    "reverse": "flip 2", "pal": "720 x 576", "quit-busy": "flip 1",
    "esc": "flip 2", "combo": "flip 2", "held": "flip 3",
}
for case in [*success, *errors]:
    path = Path("events.log")
    path.write_text("")
    env = dict(os.environ, CASE=case)
    if env.get("FRAMES") and case in {"normal", "empty", "sd", "fullhd"}:
        env["FRAME"] = str(Path(env["FRAMES"]) / (case + ".ppm"))
    run = subprocess.run(["./test"], env=env, text=True, stdout=subprocess.PIPE, timeout=10)
    events, screen = path.read_text(), run.stdout
    assert run.returncode == int(case in errors), (case, run.returncode, events)
    if case in errors:
        assert "ERROR " + errors[case] in events, (case, events)
        if case == "dialog-timeout":
            assert "Dialog timed out" in screen
    else:
        assert success[case] in screen, (case, screen)
        if case not in {"no-log", "quit-busy"}:
            assert "[8] Live screen displayed" in events and "ERROR" not in events, (case, events)
        if case in {"esc", "combo", "held", "reverse"}:
            assert "requested by ESC" in events
            assert screen.count("flip ") == (3 if case == "held" else 2)
        if case == "long":
            assert "120 live frames" in events
        if case == "unplug":
            assert "state 2 X0 L30 R20 L128,128 R128,128" in screen and "state 3 X1 L31 R21" in screen
        if case == "quit-busy":
            assert "requested by XMB" in events and "ERROR" not in events
    print("PASS", case)
count = len(success) + len(errors)


def script(case, keys, *want, at=0, reject=(), keep=False):
    global count
    if not keep:
        for old in Path(".").glob("km_*.bin"):
            old.unlink()
    path = Path("events.log")
    path.write_text("")
    env = dict(os.environ, CASE=case, KEYS=bytes.fromhex(keys).hex())
    if at and env.get("FRAMES"):
        env.update(FRAME=str(Path(env["FRAMES"]) / (case + ".ppm")), AT=str(at))
    run = subprocess.run(["./test"], env=env, text=True, stdout=subprocess.PIPE, timeout=10)
    log = path.read_text()
    screen = run.stdout
    assert run.returncode == 0 and "[9] Exit status 0" in log, (case, log)
    for marker in want:
        assert marker in screen or marker in log, (case, marker, log, [
            line for line in screen.splitlines() if line.startswith(("menu", "send", "state"))])
    for marker in reject:
        assert marker not in screen and marker not in log, (case, marker)
    count += 1
    print("PASS", case)


# Two hex digits per frame. 00 releases all keys and ff denotes no new report.
script("edit", "00 3a 00 28 00 2c 00 3b 00 3a 00 2c 00 e0 00",
       "menu 5 screen3", "Profil tersimpan", "state 12 X1", "state 14 X0", at=8)
script("reload", "2c 00 e0", "Mapper profile=1", "state 1 X1", "state 3 X0", keep=True)
script("backup", "3a 00 4c 00 3b", "Profil tersimpan", "key00", keep=True)
script("newest", "2c", "state 1 X0", "key00", keep=True)
Path("km_map1.bin").write_bytes(b"broken")
script("fallback-profile", "2c", "Mapper profile=1", "state 1 X1", keep=True)
Path("km_map0.bin").write_bytes(bytes(58))
script("corrupt", "e1", "Mapper profile=-1", "Profil rusak", "state 1 X1", keep=True)
script("no-save", "3a 00 4c 00 3b", "Gagal menyimpan", "Belum disimpan")
script("cancel", "00 3a 00 28 28 00 29 00 3a 00 e1", "menu 5 screen3",
       "menu 7 screen2", "state 11 X1", reject=["Belum disimpan"], at=6)
script("swap", "3a 00 28 00 15 00 3a 00 15 00 e1", "Ditukar dengan Circle", "state 9 X1", "state 11 X0")
script("modifier", "3a 00 28 00 e5 00 3a 00 e5 00 e0", "R Shift", "state 9 X1", "state 11 X0 L31")
for k in ("e0", "e1", "e2", "e4", "e5", "e6"):
    for style in ("raw-mod", "flag-mod", "only-mod"):
        script(style, f"3a 00 28 00 {k} 00 3a 00 {k} 00", f"key{k}",
               "menu 5 screen2", "state 9 X1", "state 10 X0")
    script("only-mod", f"3a 00 28 {k} 00 3a 00 {k} 00", f"key{k}", "menu 4 screen2", "state 8 X1")
    script("quick-mod", f"3a 00 28 {k} 00 3a 00 {k} 00", f"key{k}", "state 8 X1", "state 9 X0")
script("held-mod", "3a 00 f9 e0 00 e6", "menu 4 screen3", "menu 6 screen2", "keye6")
script("sides", "3d e2 e4 fa 00", "2 Kiri     Ctrl 0     Shift 0     Alt 1",
       "3 Kanan     Ctrl 1     Shift 0     Alt 0", "4 Paket    4        Mask 0x21", at=4)
script("pick-cancel", "3a 00 3d 00 51 00 29", "menu 3 screen9", "menu 7 screen2",
       reject=["Belum disimpan"])
script("pick-mod", "3a 00 3d 00 51 00 4f 00 28 00 3b 00 3a 00 e6 00 e2",
       "menu 7 screen9", "menu 9 screen2", "R Alt", "keye6", "Profil tersimpan",
       "state 15 X1", "state 17 X0", at=7)
script("pick-reload", "e6 00 e2", "state 1 X1", "state 3 X0", keep=True)
script("pick-swap", "3a 00 3d 00 52 00 28 00 3a 00 e0 00 e1", "Ditukar dengan L3",
       "state 11 X1 L30", "state 13 X0 L31")
script("capture-event", "3a 00 28 00 f7 00 3a 00 1a 00", "mode 5 event", "mode 6 packet",
       "menu 5 screen2", "state 9 X0 L30 R20 L128,0", "state 10 X0 L30 R20 L128,128")
script("packet-only", "3a 00 28 00 f7 f6 00", "menu 5 screen3", "menu 6 screen2", "keye1")
script("event-chord", "3a 00 28 00 f8 00 3a 00 e5 00 2c", "keye5", "state 9 X1", "state 11 X0")
script("restore-packet", "3a 00 28 00 e5 00 00 3a 00 e5", "Keyboard packet restore failed",
       "mode 7 packet", "state 10 X1")
script("event-cancel", "3a 00 28 00 00 29 00", "mode 5 event", "RAW / EVENT", "mode 7 packet",
       "menu 6 screen2", at=5)
script("capture-enter", "3a 00 28 00 28 00 3a 00 28", "state 9 X1", "key28")
script("capture-f1", "3a 00 28 00 3a 00 3a 00 3a 00 fe", "state 9 X1", "menu 11 screen2")
script("capture-esc", "00 3a 00 45 00 3a 00 29", "state 8 X1", "Esc dipasang")
script("analog", "3a 00 4f 00 52 00 28 00 2c 00 3a 00 2c",
       "menu 5 screen2 row24 group1", "state 13 X0 L30 R20 L128,128 R255,128", at=5)
script("categories", "3a 00 50 00 50 00 51 00 50 00 50",
       "row0 group3", "row13 group2", "row14 group2", "row17 group1", "row0 group0")
script("settings", "3a 00 2e 00 3f 00 41 00 42 00 3b", "gain9 inv1", "Deadzone   1", "Analog kiri")
script("reset", "3a 00 4c 00 3c 00 29 00 3c 00 28 00 3a 00 e1",
       "menu 5 screen4", "menu 7 screen2", "Profil bawaan diterapkan", "state 15 X1")
script("quit-dirty", "3a 00 4c 00 3a 00 29 00 4c", "Perubahan belum disimpan", "Exit requested by ESC")
script("click", "00 3a 00 28 00 00 00 3a 00 00", "Ditukar dengan R2", "M1", "state 10 X1 L30 R20")
script("usb", "00 3d 04 00 29 00", "Terakhir    A", "Kiri 1", "menu 5 screen0", at=3)
script("hold", "1a ff ff 00 01 0c 0d 0e 0f 00",
       "state 3 X0 L30 R20 L128,0", "state 4 X0 L30 R20 L128,128",
       "R128,0 key", "R0,128 key", "R128,255 key", "R255,128 key")
script("read-error", "1a 1a", "state 2 X0 L30 R20 L128,128")
script("rollover", "1a 01", "state 2 X0 L30 R20 L128,128")
script("mouse-hold", "00 00 00", "state 1 X0 L30 R21 L128,128 R168,112",
       "state 2 X0 L30 R21 L128,128 R128,128", "state 3 X0 L30 R20")
script("physical", "00 00 00 00 00 2c 00 00 00 00 00 2c 00 2c",
       "menu 4 screen3", "Profil tersimpan", "state 12 X1", "send 14 00/40", "Input terbaca", at=8)
script("pad", "00 3e e1 00 0d 1a 00 3a 00 3a 00 3e",
       "send 3 00/40 R128,128 L128,128", "send 5 00/00 R0,128", "send 6 00/00 R128,128 L128,0",
       "send 8 00/00 R128,128 L128,128", "LDD non-neutral readback OK", "pad ended", at=3)
script("chord", "3e 00 fd fc 00", "send 3 00/40 R255,128 L255,0", "send 4 00/40 R255,128 L128,128",
       "send 5 00/00 R128,128 L128,128")
script("mouse-limit", "3e 00", "send 1 00/00 R255,0 L128,128")
script("mouse-map", "3a 00 3f 00 42 00 3a 00 00 3a 00 41 00 41 00 41 00 3a 00 00",
       "state 9 X0 L30 R20 L144,136 R128,128", "state 20 X0 L30 R20 L128,128 R128,128")
script("overlay", "3e 00 e1 e1 e1 00 e1", "send 3 00/40", "send 4 00/00", "send 5 00/00", "send 7 00/40")
for case, msg in (("pad-init", "LDD init"), ("pad-register", "LDD register"),
                  ("pad-port", "LDD port"), ("pad-insert", "LDD insert"),
                  ("pad-read", "Gagal baca"), ("pad-mismatch", "Tahan tombol")):
    script(case, "00 3e e1 00", msg, "state 3 X1", reject=["Input terbaca", "readback OK"])
script("pad-delay", "3e e1 e1 e1 e1 e1 00", "Menunggu port", "LDD port=2 attempts=6",
       "send 6 00/40", "LDD non-neutral readback OK", reject=["send 2 ", "LDD port failed"])
script("pad-timeout", "3e " + "e1 " * 22, "LDD port failed 0x80121102", "LDD unregister=0x00000000",
       reject=["send ", "Input terbaca"])
script("pad-cancel", "3e 00 3e 00", "Menunggu port", "LDD unregister=0x00000000",
       reject=["send ", "Input terbaca", "LDD port failed"])
script("gta-foot", "3e 00 e1 2c 09 15 14 2b e0 1a 0d",
       "send 3 00/40", "send 4 00/80", "send 5 00/10", "send 6 00/20",
       "send 7 00/08", "send 8 00/04", "send 9 02/00", "send 10 00/00 R128,128 L128,0", at=2)
script("gta-car", "3e 00 44 00 1a 16 04 07 2c 08 00 44 00 1a",
       "send 5 00/02", "send 6 00/01", "send 7 00/00 R128,128 L0,128",
       "send 8 00/00 R128,128 L255,128", "send 9 00/08", "send 10 02/00",
       "send 14 00/00 R128,128 L128,0", at=5)
# BLES01807, no dashes. Save button A for Cross for this ID only.
pick = "43 00 51 00 28 00 05 0f 08 16 27 1e 25 27 24 00 28 00 "
script("per-title", pick+"28 00 04 00 3b 00 3a 00 04",
       "track 17 id=BLES01807 mode=0 custom=0", "track 23 id=BLES01807 mode=0 custom=1",
       "state 27 X1", at=23)
script("recents", "43 00 51 00 51 00 28 00 3a 00 04", "track 1 id= mode=0 custom=0",
       "track 7 id=BLES01807 mode=0 custom=1", "state 11 X1", at=6, keep=True)
script("save-car", pick+"44 00 28 00 05 00 3b 00 44 00 3a 00 04",
       "track 25 id=BLES01807 mode=1 custom=1", "state 31 X1", keep=True)
script("load-car", pick+"44 00 3a 00 05", "track 19 id=BLES01807 mode=1 custom=1",
       "state 23 X1", keep=True)
script("reject-id", "43 00 51 00 28 00 08 00 28", "Title ID harus 9", "menu 9 screen7")
script("dirty-switch", "3a 00 4c 00 44 00 43", "Simpan dulu", "menu 7 screen2")
script("ps-live", "3e 00 4a 4a 00", "PS 3 1", "PS 4 1", "PS 5 0", "Tombol PS dikirim", at=3)
script("ps-menu", "3a 00 50 00 52 00 28 00 05 00 3b 00 3a 00 3e 00 05 00",
       "row12 group3", "PS (Menu)", "PS 17 1", "PS 18 0", "Profil tersimpan", at=6)
script("ps-reload", "3e 00 4a 00 05 00", "PS 3 0", "PS 5 1", "PS 6 0", keep=True)
script("ps-drive", "3e 00 44 00 4a 00", "PS 5 1", "PS 6 0")
script("ps-overlay", "3e 00 4a 4a 4a 00 4a 00", "PS 3 1", "PS 4 0", "PS 5 0", "PS 7 1")
script("ports", "3e 00 3d 00 4a 00", "HOME (HID 0x4A)", "PORT STIK DI APLIKASI INI", "LDD port=2", at=4)

# Exact 58-byte v1.10-v1.21 record. Test migration, rollback, Home collision.
def legacy(home):
    for old in Path(".").glob("km_*.bin"):
        old.unlink()
    body = bytearray(b"KMP1\x08") + bytearray(52)
    body[5] = 0x4a if home else 0x05
    body[5+12], body[5+16], body[5+23] = 0x52, 0x1a, 0x0f
    body[5+24+7] = 1
    body[-4:] = bytes((11, 1, 3, 0))
    check = 0
    for x in body:
        check = (check*31+x) & 255
    Path("km_map0.bin").write_bytes(body + bytes([check]))

legacy(False)
script("legacy", "3e 00 4a 00 05 00 52 00 1a 00 0f 00 3a 00 3b",
       "PS 3 1", "send 5 00/40", "send 7 10/00", "send 9 00/00 R128,128 L128,0",
       "send 11 00/00 R255,128", "gain11 inv1", keep=True)
assert Path("km_map0.bin").read_bytes()[:4] == b"KMP1"
new = Path("km_map1.bin").read_bytes()
assert len(new)==60 and new[:5]==b"KMP2\x09" and new[5+25+7]==1 and new[5+12]==0x4a
Path("km_map1.bin").write_bytes(new[:-1])
script("legacy-backup", "3e 00 05", "send 3 00/40", keep=True)
legacy(True)
script("legacy-home", "3e 00 4a", "send 3 00/40", "PS 3 0", keep=True)
script("wm-ok", "42 00 28 00 28 00 29", "Plugin dimuat", "webMAN load request", "menu 7 screen0", at=2)
script("wm-gameonly", "42 00 3e 00 28 00", "HANYA GAME", "Plugin dimuat", at=4)
script("wm-ok", "42 00 3e 00 3e 00 28", "XMB + MENU PS + GAME", "Plugin dimuat")
script("wm-reply", "42 00 28 00 00", "XMB + MENU PS + GAME", "M1 | Plugin", "Keyboard tetap terpasang", at=5)
script("wm-test", "42 00 3f 00 28 00", "Plugin dimuat", "uji analog", "webMAN load request", at=4)
script("wm-usb", "42 00 40 00 28 00", "Plugin dimuat", "Coba keyboard USB", "webMAN load request", at=4)
script("wm-usb", "42 00 3f 00 40 00 28 00", "Plugin dimuat", "webMAN load request")
script("wm-test", "42 00 40 00 3f 00 28 00", "Plugin dimuat", "webMAN load request")
script("wm-ok", "42 00 40 00 40 00 28 00", "Plugin dimuat", "webMAN load request")
script("wm-hid", "42 00 41 00 28 00", "Plugin dimuat", "Uji HID sekali", "webMAN load request", at=4)
script("wm-hid", "42 00 40 00 41 00 28 00", "Plugin dimuat", "webMAN load request")
script("wm-ok", "42 00 41 00 41 00 28 00", "Plugin dimuat", "webMAN load request")
script("wm-id", "42 00 41 00 1e 1f 20 21 04 05 06 08 2a 07 00 28", "1234ABCD", "Plugin dimuat", at=14)
script("wm-id", "42 00 41 00 1e 1f 28", "Lengkapi 8 digit", reject=["webMAN load request"])
script("wm-id", "42 00 41 00 1e 1f 20 21 27 00 27 00 27 00 27 00 28", "tidak valid", reject=["webMAN load request"])
script("wm-hid", "42 00 41 00 1e 1f 4c 00 28", "ID USB opsional    Auto", "Plugin dimuat")
script("wm-verify", "42 00 40 00 28", "Mode plugin gagal", reject=["webMAN load request"])
script("wm-storage", "42 00 3f 00 28", "Mode plugin gagal", reject=["webMAN load request"])
script("wm-full", "42 00 28 00", "Slot kosong tidak terdeteksi", reject=["webMAN load request"])
script("wm-off", "42 00 28 00", "webMAN tidak merespons", reject=["webMAN load request"])
script("wm-already", "42 00 28 00", "Plugin sudah dimuat", reject=["webMAN load request"])
script("wm-reply", "42 00 41 00 28 00 00", "M0 | Tunggu", "M1 | Plugin", "VSH replied", at=7)
script("wm-last", "42 00", "Hasil terakhir     KM | H4-A", keep=True, at=2)
script("wm-version", "42 00 28 00", "M3 | Versi plugin berbeda", reject=["M1 | Plugin"])
script("wm-stale", "42 00 28 " + "00 "*85, "M2 | Plugin belum menjawab",
       "Status awal     Plugin sudah dimuat", reject=["M1 | Plugin"], at=86)
script("wm-off", "42 00 28 " + "00 "*85, "M2 | Plugin belum menjawab",
       "Status awal     webMAN tidak merespons", reject=["M1 | Plugin"], at=86)
script("wm-cancel", "42 00 29 00", "menu 3 screen0", reject=["webMAN load request"])
print(count, "host tests passed")
