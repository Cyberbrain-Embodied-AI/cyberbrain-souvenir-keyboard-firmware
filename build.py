"""Build and validate a CH552G image. Requires SDCC with the mcs51 backend."""
import argparse
import hashlib
from pathlib import Path
import subprocess
import tempfile

if not __debug__:
    raise SystemExit("Run without Python optimization so all HEX validation checks execute.")

root = Path(__file__).resolve().parent
parser = argparse.ArgumentParser()
parser.add_argument("--out", type=Path, default=root / "CyberBrain-3K-Remap-lab.hex")
parser.add_argument("--vid", type=lambda n: int(n, 0), default=0x1209)
parser.add_argument("--pid", type=lambda n: int(n, 0), default=0x0001)
args = parser.parse_args()
if not 0 < args.vid < 0xffff or not 0 <= args.pid <= 0xffff:
    parser.error("Invalid USB VID or PID")
with tempfile.TemporaryDirectory() as folder:
    out = Path(folder) / "keyboard.ihx"
    subprocess.run(["sdcc", "-mmcs51", "--model-small", "--opt-code-size",
                    "--iram-size", "0x100", "--xram-loc", "0xc0", "--xram-size", "0x340",
                    "--code-size", "0x3800", f"-DUSB_VID={args.vid}", f"-DUSB_PID={args.pid}",
                    "-o", str(out), str(root / "keyboard.c")], check=True)
    raw = out.read_bytes()
image = {}
eof = False
for line in raw.decode("ascii").splitlines():
    assert line.startswith(":") and not eof
    data = bytes.fromhex(line[1:])
    assert len(data) == data[0] + 5 and sum(data) % 256 == 0
    kind = data[3]
    if kind == 1:
        assert data[0] == 0
        eof = True
        continue
    assert kind == 0
    start = int.from_bytes(data[1:3], "big")
    for address, byte in enumerate(data[4:-1], start):
        assert address not in image and address < 0x3800
        image[address] = byte
assert eof and image[0] == 0x02  # 8051 LJMP reset vector
linked = bytes(image.get(i, 255) for i in range(max(image) + 1))
assert bytes([18, 1, 0, 2, 0, 0, 0, 64]) + args.vid.to_bytes(2, "little") + args.pid.to_bytes(2, "little") in linked
assert "CyberBrain 3K".encode("utf-16-le") in linked
args.out.write_bytes(raw)
print(f"{args.out.name}: {len(image)} programmed bytes, highest address 0x{max(image):04X}, SHA256 {hashlib.sha256(raw).hexdigest()}")
