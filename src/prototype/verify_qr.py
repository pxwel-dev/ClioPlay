"""Decode the simulated optical transfers directly from their native framebuffer."""
from pathlib import Path
import sys
import cv2
import numpy as np

log = Path(__file__).resolve().parents[1] / "build" / "check.log"
root = Path(sys.argv[1]) if len(sys.argv)>1 else Path(next(line[12:] for line in log.read_text().splitlines() if line.startswith("Captures in ")))
decoder = cv2.QRCodeDetector()
scanned = {}
pair_corners = {}
for p in sorted(root.glob("*.payload")):
    pixels = np.fromfile(p.with_suffix(".raw"), np.uint8).reshape(272, 480, 2)
    frame = cv2.cvtColor(pixels, cv2.COLOR_BGR5652BGR)
    data, corners, _ = decoder.detectAndDecode(frame)
    assert data and data == p.read_text(), p.name
    left, right = corners[0, :, 0].min(), corners[0, :, 0].max()
    if p.stem in {"sync-left", "suspend"}:
        assert right < 224
    elif p.stem in {"pair", "connected"}:
        assert left >= 256
        pair_corners[p.stem] = corners.copy()
    else:
        assert left >= 256
    scanned[p.stem] = data
    print(p.stem, "decoded", len(data), "bytes at native resolution")
assert {"pair", "connected", "summary", "shutdown", "suspend", "sync-left", "sync", "sync-next"} <= scanned.keys()
assert scanned["pair"] == scanned["connected"]
assert np.allclose(pair_corners["pair"], pair_corners["connected"], atol=1), "Pairing QR moved"
session = scanned["sync"].split(":")[1]
sequence = [v.split(":")[2] for v in scanned.values() if v.startswith(f"CS1:{session}:")]
count = int(sequence[0].split("/")[1])
assert set(sequence) == {f"{i}/{count}" for i in range(count)}
print("All", count, "acknowledged frames matched the simulator payloads.")
