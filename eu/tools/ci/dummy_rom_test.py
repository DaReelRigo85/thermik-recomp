"""Run the whole setup of a release (Windows or Linux) with an empty stand-in for the ROM.

    python eu/tools/ci/dummy_rom_test.py <release folder> <work folder>

Works on a copy whose checksum is replaced. The "ROM" is only zeros, so the game
could never run; the test shows that every shipped tool runs, from a folder with
spaces, up to a linked program.
"""
import hashlib, os, re, shutil, subprocess, sys
from pathlib import Path

sys.stdout.reconfigure(encoding="utf-8", errors="replace")
release, work = Path(sys.argv[1]).resolve(), Path(sys.argv[2]).resolve()
copy = work / "Recomp Library" / "Thermic64"
data = work / "Recomp Library" / "data"
shutil.copytree(release, copy, symlinks=True)
windows = os.name == "nt"
launcher = [str(copy / "Thermic64.exe")] if windows else [sys.executable, str(copy / "Thermic64")]

rom = bytearray(8 * 1024 * 1024)
rom[:4] = b"\x80\x37\x12\x40"
rom[0x20:0x34] = b"Pilot Wings64".ljust(20)  # splat writes the header as text
rom[0x3B:0x3F] = b"NPWP"
rom_path = work / "Recomp Library" / "dummy rom.z64"
rom_path.write_bytes(rom)
sha1 = hashlib.sha1(rom).hexdigest()
real = "fa4e0a1941eea83e09ca00197569e2464d70ecb0"
for name in ("Thermic64", "source/eu/tools/build_eu_elf.sh", "source/eu/config/pilotwings64.eu.yaml"):
    path = copy / name
    text = path.read_bytes()
    assert real.encode() in text, name
    path.write_bytes(text.replace(real.encode(), sha1.encode()))

# Instruction patches and hooks name real instructions; zeros have none.
toml = copy / "source" / "eu" / "recomp" / "pilotwings64.eu.toml"
text = re.sub(r"^\[\[patches\.(instruction|hook)\]\].*?(?=^\[|\Z)", "",
              toml.read_text(encoding="utf-8"), flags=re.S | re.M)
toml.write_text(text, encoding="utf-8", newline="\n")

result = subprocess.run([*launcher, "--prepare", f"--game={rom_path}", "--data", str(data),
                         "--accept-downloads", *(["--accept-ms-license"] if windows else [])])
log = data / "build.log"
if result.returncode:
    if log.is_file():
        print("\n".join(log.read_text(encoding="utf-8", errors="replace").splitlines()[-150:]))
    sys.exit(f"setup failed with {result.returncode}")
exe = data / "build" / ("Thermic64Recomp.exe" if windows else "Thermic64Recomp")
assert exe.is_file()
env = dict(os.environ)
if not windows:
    env["LD_LIBRARY_PATH"] = str(exe.parent / "lib")
version = subprocess.run([str(exe), "--version"], capture_output=True, text=True, cwd=exe.parent, env=env, timeout=60)
print("--version:", version.returncode, version.stdout, version.stderr)
if version.returncode < 0 or version.returncode >= (0xC0000000 if windows else 126):
    sys.exit("the built program does not start")
again = subprocess.run([*launcher, "--prepare", "--data", str(data)],
                       capture_output=True, text=True)
print(again.stdout)
assert again.returncode == 0 and "Already built" in again.stdout
print("dummy setup passed")
