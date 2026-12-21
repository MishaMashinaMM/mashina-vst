"""Embed the matching firmware's generated SMP4 starter bank."""
from pathlib import Path
import sys
root = Path(sys.argv[1])
b = (root / "starter-samples.bin").read_bytes()
assert b[:4] == b"SMP4" and len(b) <= 491520
(root / "sampler_starter.h").write_text(
    "static const uint8_t sampler_starter[]={\n"
    + ",\n".join(",".join(str(v) for v in b[i:i+32]) for i in range(0,len(b),32))
    + "\n};\n")
