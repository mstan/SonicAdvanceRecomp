#!/usr/bin/env bash
# import-symbols.sh — build the pinned SAT-R decomp's sa1 target and import
# its symbols into symbols/.
#
# Run under WSL. Submodule -> byte-exact ROM -> readelf + link map -> the
# engine's shared importer. Nothing here needs root.
#
# Sonic Advance lives inside SAT-R/sa2 (the standalone SAT-R/sa1 repo moved
# there). The only ROM it reproduces is Europe (En,Ja,Fr,De,Es), sha1 eb00f101
# (sa1.sha1) — the USA dump is not a decomp target and is not supported.
#
# The submodule at third_party/sa2 is provenance: it pins the upstream
# revision. The build runs in a WSL-side clone at that SHA, because agbcc
# installs INTO the decomp tree and building over /mnt is slow.
#
# SAT-R ships its own agbcc fork (SAT-R/agbcc); the pret build is not assumed
# to be interchangeable.
#
# Usage: tools/decomp/import-symbols.sh [--force-clone]
set -euo pipefail

DECOMP_NAME="sa2"
DECOMP_URL="https://github.com/SAT-R/sa2"
AGBCC_URL="https://github.com/SAT-R/agbcc"
EXPECTED_SHA1="eb00f101af23d728075ac2117e27ecd8a4b4c3e9"
PROGRAM_ID="ASOP"
PROGRAM_NAME="Sonic Advance (Europe)"
# Runtime IWRAM code copies, as symbol pairs the importer resolves itself:
# src/core.c DmaCopy32(3, IntrMain, gIntrMainBuf, ...) and
# src/lib/m4a/m4a.c CpuCopy32(SoundMainRAM, SoundMainRAM_Buffer, ...).
CODE_COPY_PAIRS=(
  "gIntrMainBuf=IntrMain:arm"
  "SoundMainRAM_Buffer=SoundMainRAM:thumb"
  # Link cable (multi_sio.c MultiSioInit): CpuCopy32 of the ARM IRQ and
  # receive-buffer routines. Sio32MultiLoadIntr may later be copied into the
  # same IRQ buffer; that alternative is byte-verified at runtime instead
  # (src/sa1_ram_dispatch.h) so the static copy stays unambiguous.
  "gMultiSioIntrFuncBuf=MultiSioIntr:arm"
  "gMultiSioRecvFuncBuf=MultiSioRecvBufChange:arm"
)

REPO="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
SANDBOX="${DECOMP_SANDBOX:-$HOME/sa-build/sa2}"
AGBCC_SRC="${AGBCC_SRC:-$HOME/sa-build/agbcc}"
J="${J:-$(nproc)}"
IMPORTER="$REPO/gbarecomp/tools/symbol_import/import_decomp_symbols.py"
OUT="$REPO/symbols"

say() { printf '==> %s\n' "$*"; }

[ -f "$IMPORTER" ] || { echo "missing $IMPORTER — check out the gbarecomp submodule" >&2; exit 1; }

PINNED="$(git -C "$REPO" ls-tree HEAD "third_party/$DECOMP_NAME" | awk '{print $3}')"
[ -n "$PINNED" ] || { echo "third_party/$DECOMP_NAME is not a submodule" >&2; exit 1; }
say "pinned $DECOMP_NAME revision: $PINNED"

# ── 1. sandbox at the pinned revision ───────────────────────────────
if [ "${1:-}" = "--force-clone" ]; then rm -rf "$SANDBOX"; fi
mkdir -p "$(dirname "$SANDBOX")"
if [ ! -d "$SANDBOX/.git" ]; then
    say "cloning $DECOMP_URL into $SANDBOX"
    git clone --quiet "$DECOMP_URL" "$SANDBOX"
fi
git -C "$SANDBOX" fetch --quiet origin
git -C "$SANDBOX" checkout --quiet --detach "$PINNED"

# ── 2. SAT-R agbcc ──────────────────────────────────────────────────
if [ ! -x "$SANDBOX/tools/agbcc/bin/old_agbcc" ]; then
    if [ ! -x "$AGBCC_SRC/agbcc" ]; then
        say "building $AGBCC_URL"
        rm -rf "$AGBCC_SRC"
        git clone --quiet "$AGBCC_URL" "$AGBCC_SRC"
        (cd "$AGBCC_SRC" && ./build.sh >/dev/null)
    fi
    (cd "$AGBCC_SRC" && ./install.sh "$SANDBOX" >/dev/null)
fi

# ── 3. build + gate ─────────────────────────────────────────────────
# sa1 still .incbin's undecompiled data from the retail ROM, so the verified
# base ROM is an input. Gate it before it can influence the build.
BASEROM="$REPO/roms/sonic_advance_europe.gba"
[ -f "$BASEROM" ] || { echo "missing $BASEROM" >&2; exit 1; }
base="$(sha1sum "$BASEROM" | cut -d' ' -f1)"
[ "$base" = "$EXPECTED_SHA1" ] || { echo "base ROM sha1 $base != $EXPECTED_SHA1" >&2; exit 1; }
cp -f "$BASEROM" "$SANDBOX/baserom_sa1.gba"

cd "$SANDBOX"
say "building sa1"
nice -n 10 make -j"$J" GAME_NAME=sa1 rom > "$SANDBOX/build_sa1.log" 2>&1 || { tail -30 "$SANDBOX/build_sa1.log" >&2; exit 1; }

got="$(sha1sum sa1.gba | cut -d' ' -f1)"
if [ "$got" != "$EXPECTED_SHA1" ]; then
    echo "SHA-1 MISMATCH: built $got, expected $EXPECTED_SHA1" >&2
    echo "This decomp revision does not reproduce our ROM; refusing to import." >&2
    exit 1
fi
say "sa1.gba sha1 $got OK — matches game.toml [identity]"

mkdir -p "$OUT"
readelf -sW sa1.elf > "$OUT/sa1_readelf_syms.txt"
readelf -SW sa1.elf > "$OUT/sa1_readelf_sections.txt"
cp -f sa1.map "$OUT/sa1.map"
echo "$PINNED" > "$OUT/sa1_decomp_revision.txt"

# ── 4. import ───────────────────────────────────────────────────────
ccargs=()
for p in "${CODE_COPY_PAIRS[@]}"; do ccargs+=(--code-copy-pair "$p"); done

say "importing $PROGRAM_ID"
python3 "$IMPORTER" \
    --id "$PROGRAM_ID" --name "$PROGRAM_NAME" \
    --syms     "$OUT/sa1_readelf_syms.txt" \
    --sections "$OUT/sa1_readelf_sections.txt" \
    --map      "$OUT/sa1.map" \
    --rom      "$REPO/roms/sonic_advance_europe.gba" \
    "${ccargs[@]}" \
    --out "$OUT"

say "done. Next: pwsh tools/regen.ps1, then rebuild."
