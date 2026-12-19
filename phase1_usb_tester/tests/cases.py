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
        for old in Path(".").glob("km_map?.bin"):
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
script("corrupt", "e0", "Mapper profile=-1", "Profil rusak", "state 1 X1", keep=True)
script("no-save", "3a 00 4c 00 3b", "Gagal menyimpan", "Belum disimpan")
script("cancel", "00 3a 00 28 28 00 29 00 3a 00 e0", "menu 5 screen3",
       "menu 7 screen2", "state 11 X1", reject=["Belum disimpan"], at=6)
script("swap", "3a 00 28 00 06 00 3a 00 06 00 e0", "Ditukar dengan Circle", "state 9 X1", "state 11 X0")
script("modifier", "3a 00 28 00 e5 00 3a 00 e5 00 e1", "R Shift", "state 9 X1", "state 11 X0 L31")
script("capture-enter", "3a 00 28 00 28 00 3a 00 28", "state 9 X1", "Ditukar dengan Start")
script("capture-f1", "3a 00 28 00 3a 00 3a 00 3a 00 fe", "state 9 X1", "menu 11 screen2")
script("capture-esc", "00 3a 00 45 00 3a 00 29", "state 8 X1", "Esc dipasang")
script("analog", "3a 00 4f 00 52 00 28 00 2c 00 3a 00 2c",
       "menu 5 screen2 row23 group1", "state 13 X0 L30 R20 L128,128 R255,128", at=5)
script("categories", "3a 00 50 00 50 00 51 00 50 00 50",
       "row0 group3", "row12 group2", "row13 group2", "row16 group1", "row0 group0")
script("settings", "3a 00 2e 00 3f 00 41 00 42 00 3b", "gain9 inv1", "Deadzone   1", "Analog kiri")
script("reset", "3a 00 4c 00 3c 00 29 00 3c 00 28 00 3a 00 e0",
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
script("pad", "00 3e e0 00 0d 1a 00 3a 00 3a 00 3e",
       "send 3 00/40 R128,128 L128,128", "send 5 00/00 R0,128", "send 6 00/00 R128,128 L128,0",
       "send 8 00/00 R128,128 L128,128", "LDD non-neutral readback OK", "pad ended", at=3)
script("chord", "3e 00 fd fc 00", "send 3 00/40 R255,128 L255,0", "send 4 00/40 R255,128 L128,128",
       "send 5 00/00 R128,128 L128,128")
script("mouse-limit", "3e 00", "send 1 00/00 R255,0 L128,128")
script("mouse-map", "3a 00 3f 00 42 00 3a 00 00 3a 00 41 00 41 00 41 00 3a 00 00",
       "state 9 X0 L30 R20 L144,136 R128,128", "state 20 X0 L30 R20 L128,128 R128,128")
script("overlay", "3e 00 e0 e0 e0 00 e0", "send 3 00/40", "send 4 00/00", "send 5 00/00", "send 7 00/40")
for case, msg in (("pad-init", "LDD init"), ("pad-register", "LDD register"),
                  ("pad-port", "LDD port"), ("pad-insert", "LDD insert"),
                  ("pad-read", "Gagal baca"), ("pad-mismatch", "Tahan tombol")):
    script(case, "00 3e e0 00", msg, "state 3 X1", reject=["Input terbaca", "readback OK"])
print(count, "host tests passed")
