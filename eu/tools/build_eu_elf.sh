#!/usr/bin/env bash
# Milestone 1 (EU): Build pilotwings64.eu.elf from pure splat disassembly.
#
# Does not touch lib/Pilotwings64Decomp or any US files. Accepts a .z64, .v64,
# .n64 or single-ROM .zip of Pilotwings 64 (Europe), converts to big-endian
# .z64 if needed, verifies SHA-1, runs splat, assembles with GNU binutils
# (mips-linux-gnu-as/ld), and verifies that objcopy -O binary reproduces the
# EU ROM byte-for-byte.
#
#   bash eu/tools/build_eu_elf.sh <Pilotwings 64 (Europe).z64|.v64|.n64|.zip>
set -euo pipefail

EU_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
REPO="$(cd "$EU_DIR/.." && pwd)"
DECOMP="$REPO/lib/Pilotwings64Decomp"
WORK="$EU_DIR/work"
ROM_IN="${1:-}"
EU_SHA1="fa4e0a1941eea83e09ca00197569e2464d70ecb0"

if [ -z "$ROM_IN" ] || [ ! -f "$ROM_IN" ]; then
    echo "usage: bash eu/tools/build_eu_elf.sh <Pilotwings 64 (Europe).z64>" >&2
    exit 1
fi

for tool in python3 mips-linux-gnu-as mips-linux-gnu-ld mips-linux-gnu-objcopy; do
    command -v "$tool" > /dev/null || {
        echo "Missing '$tool'. Install: sudo apt install binutils-mips-linux-gnu python3 python3-venv" >&2
        exit 1
    }
done

mkdir -p "$WORK/config" "$WORK/build"

# 1. Convert input dump (.z64 / .v64 / .n64 / .zip) to big-endian .z64 and verify SHA-1
python3 - "$ROM_IN" "$WORK/baserom.eu.z64" "$EU_SHA1" << 'PYEOF'
import hashlib, sys, zipfile
from pathlib import Path

src, dst, want = Path(sys.argv[1]), Path(sys.argv[2]), sys.argv[3]
if zipfile.is_zipfile(src):
    with zipfile.ZipFile(src) as zf:
        entries = [n for n in zf.namelist() if n.lower().endswith((".z64", ".n64", ".v64"))]
        if len(entries) != 1:
            sys.exit(f"ZIP holds {len(entries)} ROMs; expected exactly 1.")
        raw = zf.read(entries[0])
else:
    raw = src.read_bytes()

head = raw[:4]
if head == b"\x80\x37\x12\x40":
    data = raw
elif head == b"\x37\x80\x40\x12":
    print("byte-swapped (.v64) image: converting to big-endian .z64")
    b = bytearray(raw)
    b[0::2], b[1::2] = raw[1::2], raw[0::2]
    data = bytes(b)
elif head == b"\x40\x12\x37\x80":
    print("little-endian (.n64) image: converting to big-endian .z64")
    b = bytearray(raw)
    for i in range(0, len(raw), 4):
        b[i:i+4] = raw[i:i+4][::-1]
    data = bytes(b)
else:
    sys.exit("Not an N64 ROM: unrecognised header magic.")

got = hashlib.sha1(data).hexdigest()
if got != want:
    sys.exit(f"This is not Pilotwings 64 (Europe).\n  got:      {got}\n  required: {want}")
dst.write_bytes(data)
print(f"EU dump verified: {got}")
PYEOF

cp "$WORK/baserom.eu.z64" "$EU_DIR/pilotwings64.eu.z64"

# 2. Locate Python environment with splat (reuse decomp .venv if present)
if [ -x "$DECOMP/.venv/bin/python3" ] && "$DECOMP/.venv/bin/python3" -c "import splat" 2>/dev/null; then
    SPLAT_PY="$DECOMP/.venv/bin/python3"
elif python3 -c "import splat" 2>/dev/null; then
    SPLAT_PY="python3"
else
    if [ ! -x "$WORK/.venv/bin/python3" ]; then
        echo "=== creating Python venv for splat ==="
        python3 -m venv "$WORK/.venv"
    fi
    SPLAT_PY="$WORK/.venv/bin/python3"
    if ! "$SPLAT_PY" -c "import splat" 2>/dev/null; then
        "$SPLAT_PY" -m pip install -q -r "$DECOMP/requirements.txt"
    fi
fi

# 3. Copy configs into workdir and run splat
rm -rf "$WORK/asm" "$WORK/bin" "$WORK/build"
mkdir -p "$WORK/config" "$WORK/build"
cp "$EU_DIR/config/pilotwings64.eu.yaml" "$WORK/config/"
cp "$EU_DIR/config/symbol_addrs.txt" "$WORK/config/"

echo "=== running splat split on EU ROM ==="
(cd "$WORK" && "$SPLAT_PY" -m splat split config/pilotwings64.eu.yaml)

# 4. Assemble every generated .s and wrap every .bin into .o matching splat's linker script
echo "=== assembling EU disassembly ==="
ASFLAGS=(-EB -mtune=vr4300 -march=vr4300 -mabi=32 -I "$DECOMP/include")

python3 - "$WORK" "$DECOMP/include" << 'PYEOF'
import concurrent.futures, os, re, subprocess, sys
from pathlib import Path

work = Path(sys.argv[1])
inc = Path(sys.argv[2])
ld_script = (work / "build" / "pilotwings64.eu.ld").read_text(encoding="utf-8")

# Collect all .o paths referenced by the generated linker script
objs = sorted(set(re.findall(r"(build/[^\s\(\)]+\.o)", ld_script)))
print(f"Linker script references {len(objs)} object files")

def build_obj(obj_rel: str):
    obj_path = work / obj_rel
    obj_path.parent.mkdir(parents=True, exist_ok=True)
    # Strip leading build/ and trailing .o -> source file in work/
    src_rel = obj_rel[len("build/"):-2]
    src_path = work / src_rel
    if not src_path.exists():
        for ext in (".s", ".bin"):
            cand = work / (src_rel + ext)
            if cand.exists():
                src_path = cand
                break
    if not src_path.exists():
        raise FileNotFoundError(f"Missing source for {obj_rel}: {src_path}")
    if src_path.suffix == ".s":
        cmd = [
            "mips-linux-gnu-as", "-EB", "-mtune=vr4300", "-march=vr4300", "-mabi=32",
            "-I", str(inc), "-I", str(src_path.parent),
            str(src_path), "-o", str(obj_path)
        ]
    elif src_path.suffix == ".bin":
        cmd = ["mips-linux-gnu-ld", "-r", "-b", "binary", str(src_path), "-o", str(obj_path)]
    else:
        raise RuntimeError(f"Unexpected source type: {src_path}")
    r = subprocess.run(cmd, cwd=work, capture_output=True, text=True)
    if r.returncode != 0:
        raise RuntimeError(f"Failed building {obj_rel}:\n{r.stderr}\n{r.stdout}")
    return obj_rel

with concurrent.futures.ThreadPoolExecutor(max_workers=os.cpu_count() or 4) as ex:
    futs = [ex.submit(build_obj, o) for o in objs]
    for f in concurrent.futures.as_completed(futs):
        f.result()
print("All objects assembled cleanly.")
PYEOF

# 5. Link EU ELF
echo "=== linking pilotwings64.eu.elf ==="
(cd "$WORK" && mips-linux-gnu-ld \
    -T build/pilotwings64.eu.ld \
    -T "$DECOMP/config/us/sym/hardware_regs.ld" \
    -T "$DECOMP/config/us/sym/pif_syms.ld" \
    -T build/undefined_funcs_auto.txt \
    -T build/undefined_syms_auto.txt \
    --no-check-sections \
    -Map build/pilotwings64.eu.map \
    -o build/pilotwings64.eu.elf)

# 6. Extract binary and verify byte-for-byte identity against EU ROM
echo "=== verifying byte-for-byte match ==="
mips-linux-gnu-objcopy -O binary "$WORK/build/pilotwings64.eu.elf" "$WORK/build/pilotwings64.eu.rebuilt.z64"

rebuilt_sha="$(sha1sum "$WORK/build/pilotwings64.eu.rebuilt.z64" | cut -d' ' -f1)"
if [ "$rebuilt_sha" != "$EU_SHA1" ]; then
    echo "ERROR: Rebuilt EU ROM does NOT match original!" >&2
    echo "  rebuilt:  $rebuilt_sha" >&2
    echo "  expected: $EU_SHA1" >&2
    cmp -l "$WORK/baserom.eu.z64" "$WORK/build/pilotwings64.eu.rebuilt.z64" | head -n 20 >&2 || true
    exit 3
fi

cp "$WORK/build/pilotwings64.eu.elf" "$EU_DIR/pilotwings64.eu.elf"
echo "=== OK: wrote eu/pilotwings64.eu.elf (rebuilt binary is byte-identical: $EU_SHA1) ==="
