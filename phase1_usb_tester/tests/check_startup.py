"""Check the PS3 executable itself. A host test starts too late to test the CRT."""
import sys
from pathlib import Path
from struct import iter_unpack, unpack
from subprocess import check_output, run
from tempfile import TemporaryDirectory

elf = Path(sys.argv[1] + ".elf")
symbols = {}
for row in check_output(["ppu-nm", "--defined-only", elf], text=True).splitlines():
    parts = row.split()
    if len(parts) == 3:
        symbols[parts[2]] = int(parts[0], 16)

def section(name):
    with TemporaryDirectory() as tmp:
        out = Path(tmp) / "section.bin"
        run(["ppu-objcopy", "-O", "binary", "-j", name, elf, out], check=True)
        return out.read_bytes()

params = unpack(">8I", section(".sys_proc_param"))
if params[1] != 0x13bcc5f6 or params[4:6] != (1001, 0x100000):
    raise SystemExit("Invalid PS3 process parameters")

# Both constructors have priority 105 on this SDK. .ctors is run in reverse.
ctors = [ptr for (ptr,) in iter_unpack(">Q", section(".ctors"))][::-1]
names = ["sbrk_init", "__syscalls_init", "init_metalock", "__glob_file_init"]
sequence = [ctors.index(symbols[name]) for name in names]
if sequence != sorted(sequence):
    raise SystemExit("Unsafe CRT initialization order. Link -lrt -llv2 before libc.")
print("Verified PS3 startup:", " -> ".join(names), "-> main")
