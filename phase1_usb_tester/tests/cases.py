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
    "normal": "1 Last key     A (HID 0x04)", "empty": "1 DISCONNECTED",
    "long": "flip 120", "two": "1 CONNECTED   Port 0", "unplug": "2 Left RELEASED",
    "bad-count": "1 Last key     NONE", "mode-error": "RAW / PACKET mode failed",
    "sd": "720 x 480", "fullhd": "1920 x 1080", "fallback": "720 x 480",
    "retry": "1280 x 720", "negative": "1 Last key     NONE", "no-log": "LIVE INPUT",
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
            assert "2 L-Ctrl 0" in screen and "3 Left PRESSED" in screen
        if case == "quit-busy":
            assert "requested by XMB" in events and "ERROR" not in events
    print("PASS", case)
print(len(success) + len(errors), "host tests passed")
