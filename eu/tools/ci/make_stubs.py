"""Empty stand-ins for the code generated from the ROM, for the compile check in
.github/workflows/eu-windows-check.yml. Refuses to touch real generated code.
"""

import sys
from pathlib import Path

EU = Path(__file__).resolve().parents[2]
FUNCS = EU / "RecompiledFuncs"
PATCHES = EU / "RecompiledPatches"

SECTIONS = """static FuncEntry stub_funcs[] = { { 0 } };
static SectionTableEntry section_table[] = { { 0 } };
static int overlay_sections_by_index[] = { 0 };
const size_t num_sections = 1;
"""

PATCH_TABLES = """static SectionTableEntry section_table[] = { { 0 } };
static FunctionExport export_table[] = { { 0 } };
static ManualPatchSymbol manual_patch_symbols[] = { { 0 } };
"""

if FUNCS.exists() or PATCHES.exists():
    sys.exit("RecompiledFuncs/ or RecompiledPatches/ exists; not overwriting.")
FUNCS.mkdir()
PATCHES.mkdir()
(FUNCS / "funcs.h").write_text("#pragma once\n")
(FUNCS / "stub.c").write_text("int pw64_stub;\n")
(FUNCS / "recomp_overlays.inl").write_text(SECTIONS)
(PATCHES / "patches.c").write_text("int pw64_patches_stub;\n")
(PATCHES / "patches_bin.c").write_text("int pw64_patches_bin_stub;\n")
(PATCHES / "recomp_overlays.inl").write_text(PATCH_TABLES)
(PATCHES / "patched_addresses.inl").write_text(
    "static const struct { int32_t vram; recomp_func_t* func; } pw64_patched_addresses[] = { { 0, nullptr } };\n")
