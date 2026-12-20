"""Validate the PS3DEV package offline. Never launch an installer or a game."""
from ast import literal_eval
from pathlib import Path
import re
import subprocess
import sys
from tempfile import TemporaryDirectory

CONTENT_ID = "UP0001-KMUSB0001_00-0000000000000000"
ENTRIES = {"ICON0.PNG", "PARAM.SFO", "USRDIR", "USRDIR/EBOOT.BIN",
           "USRDIR/km_mapper.sprx", "USRDIR/FONT-LICENSE.txt"}


def require(ok, reason):
    if not ok:
        raise SystemExit(reason)


def check(name):
    match = re.fullmatch(r"KMUSB0001-v(\d\.\d\d)", name)
    require(match, "Unexpected release name")
    version = match[1]
    pkg = Path(name + ".pkg").resolve()
    b = pkg.read_bytes()
    require(b[:8] == b"\x7fPKG\x00\x00\x00\x01", "Unexpected package header")
    require(b[48:84] == CONTENT_ID.encode(), "Wrong application ID")
    require(int.from_bytes(b[20:24], "big") == len(ENTRIES), "Unexpected item count")
    total, start, size = (int.from_bytes(b[i:i+8], "big") for i in (24, 32, 40))
    require(len(b) == total and start == 320 and start + size + 96 == total,
            "Unexpected size for the pinned PS3DEV package format")
    with TemporaryDirectory() as tmp:
        subprocess.run(["pkg", "-x", str(pkg)], check=True, cwd=tmp)
        root = Path(tmp, CONTENT_ID)
        require({f.relative_to(root).as_posix() for f in root.rglob("*")} == ENTRIES,
                "Unexpected files in installer")
        for item in sorted(ENTRIES - {"USRDIR"}):
            data = (root / item).read_bytes()
            src = (Path("build/pkg") / item).read_bytes()
            require(src and data.startswith(src), "Mismatched file: " + item)
            # The pinned packer can append zero padding to EBOOT.
            padding = data[len(src):]
            require(not padding or (item == "USRDIR/EBOOT.BIN" and len(padding) < 64
                                    and not any(padding)), "Unexpected trailer: " + item)
        meta = literal_eval(subprocess.check_output(
            ["sfo", "-p", "-l", str(root / "PARAM.SFO")], text=True))
        require(meta.get("BOOTABLE") == 1 and meta.get("CATEGORY") == "HG"
                and meta.get("TITLE_ID") == "KMUSB0001"
                and meta.get("APP_VER") == meta.get("VERSION") == "0" + version
                and meta.get("TITLE") == "PS3 K&M Mapper v" + version, "Incorrect PARAM.SFO")
    print("Checked PS3DEV size, contents, title and version", version)


if __name__ == "__main__":
    check(sys.argv[1])
