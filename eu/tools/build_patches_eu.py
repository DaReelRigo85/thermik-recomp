"""Build the port's C patches for Pilotwings 64 (Europe), isolated under eu/.

Compiles the upstream patches/*.c without editing any upstream file:
  - clocks.c, framerate.c, gfx.c, interpolation.c are compiled verbatim.
  - hud.c is adapted in eu/build/patches/gen_src/ for EU's FontMessage layout
    (s16 str16[46], size 0x74) and sFontSprite.rsp_dl stride (8304 vs 7944).
  - widescreen.c is adapted in eu/build/patches/gen_src/ for EU's uvVtxRect
    (gDPFillRectangle instead of gSPTextureRectangle).

    python3 eu/tools/build_patches_eu.py
"""

import os
import re
import shutil
import subprocess
import sys
from pathlib import Path

EU_DIR = Path(__file__).resolve().parent.parent
REPO = EU_DIR.parent
PATCHES = REPO / "patches"
DECOMP = REPO / "lib" / "Pilotwings64Decomp"
OUT = EU_DIR / "build" / "patches"
GEN_SRC = OUT / "gen_src"
RECOMPILED = EU_DIR / "RecompiledPatches"
N64RECOMP = REPO / "lib" / "N64ModernRuntime" / "N64Recomp" / "build-linux" / "N64Recomp"

CFLAGS = [
    "-target", "mips", "-mips2", "-mabi=32", "-O2", "-G0",
    "-mno-abicalls", "-mno-odd-spreg", "-mno-check-zero-division",
    "-fomit-frame-pointer", "-ffast-math", "-fno-unsafe-math-optimizations",
    "-fno-builtin", "-ffreestanding", "-nostdinc",
    "-Wall", "-Wno-incompatible-library-redeclaration", "-Wno-unused-parameter",
    "-Wno-unknown-pragmas", "-Wno-unused-variable", "-Wno-missing-braces",
    "-Wno-unsupported-floating-point-opt", "-Wno-pointer-sign", "-Wno-int-conversion",
]

DEFINES = [
    "-D_LANGUAGE_C", "-D_FINALROM", "-DNDEBUG", "-DTARGET_N64", "-DVERSION_US",
    "-DBUILD_VERSION=VERSION_D", "-DRECOMP_BUILD", "-D__sgi",
]

INCLUDES = [
    PATCHES,
    DECOMP, DECOMP / "src", DECOMP / "include", DECOMP / "include" / "kernel",
    DECOMP / "include" / "libultra", DECOMP / "include" / "libultra" / "PR",
    DECOMP / "include" / "libultra" / "compiler" / "ido",
    REPO / "lib" / "RT64" / "include",
]


def run_cmd(args, **kwargs):
    args = [str(a) for a in args]
    result = subprocess.run(args, cwd=REPO, **kwargs)
    if result.returncode != 0:
        if kwargs.get("capture_output"):
            sys.stderr.write(result.stdout or "")
            sys.stderr.write(result.stderr or "")
        sys.exit(f"failed: {' '.join(args[:5])} ...")
    return result


def rel(path: Path) -> str:
    return path.resolve().relative_to(REPO).as_posix()


def find_llvm():
    probe = (
        'for v in 21 20 19 18 17 16 15 ""; do '
        's=${v:+-$v}; '
        'c=$(command -v clang$s || true); '
        'l=$(command -v ld.lld$s || ls /usr/lib/llvm$s/bin/ld.lld 2>/dev/null || true); '
        '[ -n "$c" ] && [ -z "$CLANG" ] && CLANG=$c; '
        '[ -n "$l" ] && [ -z "$LLD" ] && LLD=$l; '
        'done; echo "$CLANG"; echo "$LLD"'
    )
    out = run_cmd(["bash", "-c", probe], capture_output=True, text=True).stdout.splitlines()
    clang, lld = (out + ["", ""])[:2]
    if not clang.strip() or not lld.strip():
        sys.exit("clang and ld.lld were not both found.")
    return clang.strip(), lld.strip()


def adapt_source(src: Path) -> Path:
    """Apply verified EU-specific adjustments to hud.c and widescreen.c in build dir."""
    if src.name == "hud.c":
        text = src.read_text(encoding="utf-8")
        # 1. EU FontMessage has s16 str16[46] (size 0x74 = 116 bytes) instead of str16[44] (0x70 = 112)
        old_msg = "    s16 str16[44];\n    ParsedUVFT* font;\n} FontMessage; // size = 0x70"
        new_msg = "    s16 str16[46];\n    ParsedUVFT* font;\n} FontMessage; // size = 0x74 (EU)"
        assert old_msg in text, "EU adapter: expected FontMessage definition in patches/hud.c"
        text = text.replace(old_msg, new_msg, 1)

        # 2. EU sFontSprite.rsp_dl stride per framebuffer is 8304 (519*16) instead of 7944
        old_stride = "sFontCursor = &sFontSprite.rsp_dl[gGfxFbIndex * 7944];"
        new_stride = "sFontCursor = &sFontSprite.rsp_dl[gGfxFbIndex * 8304];"
        assert old_stride in text, "EU adapter: expected 7944 stride in patches/hud.c"
        text = text.replace(old_stride, new_stride, 1)

        out = GEN_SRC / "hud.c"
        out.write_text(text, encoding="utf-8", newline="\n")
        return out

    if src.name == "widescreen.c":
        text = src.read_text(encoding="utf-8")
        # EU uvVtxRect emits gDPFillRectangle (opcode 0xF6) instead of gSPTextureRectangle.
        old_rect = "    gSPTextureRectangle(gGfxDisplayListHead++, x0 << 2, (SCREEN_HEIGHT - y0) << 2, x1 << 2, (SCREEN_HEIGHT - y1) << 2, 1, 0, 0, 0x20, 0x20);"
        new_rect = "    gDPFillRectangle(gGfxDisplayListHead++, x0, SCREEN_HEIGHT - y0, x1, SCREEN_HEIGHT - y1);"
        assert old_rect in text, "EU adapter: expected gSPTextureRectangle in patches/widescreen.c"
        text = text.replace(old_rect, new_rect, 1)

        out = GEN_SRC / "widescreen.c"
        out.write_text(text, encoding="utf-8", newline="\n")
        return out

    return src


def write_bin_as_c(binary: Path, out: Path) -> int:
    data = binary.read_bytes()
    lines = [
        "/* GENERATED by eu/tools/build_patches_eu.py from patches.bin -- do not edit. */",
        "#include <stddef.h>",
        f"const size_t pw64_patches_bin_size = {len(data)};",
        f"const unsigned char pw64_patches_bin[{max(len(data), 1)}] = {{",
    ]
    for i in range(0, len(data), 16):
        lines.append("    " + ", ".join(f"0x{b:02X}" for b in data[i:i + 16]) + ",")
    if not data:
        lines.append("    0")
    lines.append("};")
    out.write_text("\n".join(lines) + "\n", encoding="utf-8", newline="\n")
    return len(data)


def patched_functions() -> list:
    text = (RECOMPILED / "recomp_overlays.inl").read_text(encoding="utf-8")
    names = []
    for block in re.findall(r"static FuncEntry section_\d+_recomp_(?:force_)?patch_funcs\[\] = \{(.*?)\};", text, re.S):
        names += re.findall(r"\.func = (\w+)", block)
    return names


def game_ignored_functions() -> set:
    text = (EU_DIR / "recomp" / "pilotwings64.eu.toml").read_text(encoding="utf-8")
    block = re.search(r"^ignored\s*=\s*\[(.*?)\]", text, re.S | re.M)
    return set(re.findall(r'"(\w+)"', block.group(1))) if block else set()


def game_function_addresses() -> dict:
    text = (EU_DIR / "RecompiledFuncs" / "context" / "dump.toml").read_text(encoding="utf-8")
    return {m.group(1): int(m.group(2), 16)
            for m in re.finditer(r'\{ name = "(\w+)", vram = (0x[0-9A-Fa-f]+)', text)}


def check_and_map_replacements() -> None:
    names = patched_functions()
    missing = sorted(set(names) - game_ignored_functions())
    if missing:
        sys.exit("Patched functions missing from eu/recomp/pilotwings64.eu.toml ignored:\n"
                 + "".join(f"  {n}\n" for n in missing))

    addresses = game_function_addresses()
    lines = ["/* GENERATED by eu/tools/build_patches_eu.py -- do not edit. */",
             "static const struct { int32_t vram; recomp_func_t* func; } pw64_patched_addresses[] = {"]
    for name in names:
        if name not in addresses:
            sys.exit(f"{name} is not in EU reference symbols")
        lines.append(f"    {{ (int32_t)0x{addresses[name]:08X}u, {name} }},")
    lines += ["    { 0, NULL },", "};"]
    (RECOMPILED / "patched_addresses.inl").write_text("\n".join(lines) + "\n", encoding="utf-8", newline="\n")
    print(f"  {len(names)} EU game function(s) replaced: {', '.join(names) if names else 'none'}")


def main() -> int:
    if not (EU_DIR / "RecompiledFuncs" / "context" / "dump.toml").is_file():
        sys.exit("EU reference symbols missing. Run eu/tools/recompile_eu.sh first.")
    if not N64RECOMP.is_file():
        sys.exit("N64Recomp is not built. Run tools/wsl_build_recompiler.sh first.")

    clang, lld = find_llvm()
    print(f"  using {clang} and {lld}")

    OUT.mkdir(parents=True, exist_ok=True)
    GEN_SRC.mkdir(parents=True, exist_ok=True)
    sources = sorted(PATCHES.glob("*.c"))
    objects = []
    for source in sources:
        actual = adapt_source(source)
        obj = OUT / (source.stem + ".o")
        print(f"  cc  {rel(actual)}")
        run_cmd([clang, *CFLAGS, *DEFINES, *[f"-I{rel(p)}" for p in INCLUDES],
                 "-c", rel(actual), "-o", rel(obj)])
        objects.append(obj)

    elf = OUT / "patches.elf"
    print(f"  ld  {rel(elf)}")
    run_cmd([lld, *[rel(o) for o in objects], "-nostdlib",
             "-T", rel(PATCHES / "patches.ld"), "-T", rel(PATCHES / "syms.ld"),
             "-Map", rel(OUT / "patches.map"),
             "--unresolved-symbols=ignore-all", "--emit-relocs", "-o", rel(elf)])

    if RECOMPILED.exists():
        shutil.rmtree(RECOMPILED)
    RECOMPILED.mkdir()
    print("  N64Recomp eu/recomp/patches.eu.toml")
    run_cmd([rel(N64RECOMP), rel(EU_DIR / "recomp" / "patches.eu.toml")])

    check_and_map_replacements()
    size = write_bin_as_c(RECOMPILED / "patches.bin", RECOMPILED / "patches_bin.c")
    print(f"EU patches: {len(sources)} source file(s), {size} bytes of data")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
