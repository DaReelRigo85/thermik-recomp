#!/usr/bin/env bash
# Milestone 2 (EU): Run N64Recomp and RSPRecomp over eu/pilotwings64.eu.elf and eu/pilotwings64.eu.z64.
set -euo pipefail

EU_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
REPO="$(cd "$EU_DIR/.." && pwd)"
BIN="$REPO/lib/N64ModernRuntime/N64Recomp/build-linux"

for tool in N64Recomp RSPRecomp; do
    if [ ! -x "$BIN/$tool" ]; then
        echo "$tool is not built -- run tools/wsl_build_recompiler.sh first" >&2
        exit 1
    fi
done
if [ ! -f "$EU_DIR/pilotwings64.eu.elf" ] || [ ! -f "$EU_DIR/pilotwings64.eu.z64" ]; then
    echo "EU ELF/ROM missing -- run eu/tools/build_eu_elf.sh <eu-dump> first" >&2
    exit 1
fi

cd "$EU_DIR"
rm -rf RecompiledFuncs
mkdir -p RecompiledFuncs

echo "=== N64Recomp (EU): the game ==="
"$BIN/N64Recomp" recomp/pilotwings64.eu.toml 2> "$EU_DIR/RecompiledFuncs/recompile.log" || {
    grep -v '^\[WARN\]' "$EU_DIR/RecompiledFuncs/recompile.log" | tail -30 >&2
    exit 1
}
grep -v '^\[WARN\]' RecompiledFuncs/recompile.log | tail -10 || true

tail -1 RecompiledFuncs/funcs.h | grep -q '#endif' || {
    echo "eu/RecompiledFuncs/funcs.h is truncated" >&2
    exit 1
}

echo "=== reference symbols (dump.toml, data_dump.toml) ==="
mkdir -p RecompiledFuncs/context
(cd RecompiledFuncs/context && "$BIN/N64Recomp" ../../recomp/pilotwings64.eu.toml --dump-context > /dev/null)

echo "=== declarations for runtime-provided libultra ==="
python3 tools/gen_reimplemented_decls_eu.py

echo "=== RSPRecomp (EU): aspMain audio microcode ==="
"$BIN/RSPRecomp" recomp/aspMain.eu.toml

echo
echo "EU files        : $(ls RecompiledFuncs/*.c | wc -l)"
echo "EU declarations : $(grep -c ';' RecompiledFuncs/funcs.h || true)"
