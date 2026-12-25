#!/usr/bin/env bash
set -euo pipefail

# POSIX / macOS equivalent of Recompile.ps1
# Usage: ./ports/mercenaries/scripts/recompile-macos.sh [GAME_DIR] [MAX_PASSES]

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PORT_ROOT="$(cd "$SCRIPT_DIR/.." && pwd)"
REPO_ROOT="$(cd "$PORT_ROOT/../.." && pwd)"

GAME_DIR="${1:-$REPO_ROOT/game_files/mercenaries-retail}"
MAX_PASSES="${2:-32}"
PYTHON="${PYTHON:-$REPO_ROOT/.venv/bin/python}"
if [ ! -x "$PYTHON" ]; then
    PYTHON="$(command -v python3)"
fi

XBE_PATH="$GAME_DIR/default.xbe"
ANALYSIS_ROOT="$PORT_ROOT/analysis"
DISASM_ROOT="$ANALYSIS_ROOT/disasm"
FUNC_ID_ROOT="$ANALYSIS_ROOT/func_id"
RECOMP_ROOT="$ANALYSIS_ROOT/recomp"
XBE_JSON="$ANALYSIS_ROOT/xbe.json"
GENERATED_ROOT="$PORT_ROOT/src/recomp/gen"
MANUAL_SEEDS="$PORT_ROOT/manual-seeds.json"
MERGED_SEEDS="$ANALYSIS_ROOT/seeds.json"
EXPECTED_XBE_HASH="aa08ea21d952ac35f49c02c7e2ed08aa25ad7535fbbbccc95636775f37be99d7"

if [ ! -f "$XBE_PATH" ]; then
    echo "Error: default.xbe not found at: $XBE_PATH" >&2
    exit 1
fi

ACTUAL_HASH="$("$PYTHON" -c "import hashlib,sys; print(hashlib.sha256(open(sys.argv[1],'rb').read()).hexdigest())" "$XBE_PATH")"
if [ "$ACTUAL_HASH" != "$EXPECTED_XBE_HASH" ]; then
    echo "Error: Unsupported default.xbe SHA256. Expected $EXPECTED_XBE_HASH, got $ACTUAL_HASH." >&2
    exit 1
fi

mkdir -p "$ANALYSIS_ROOT"
cd "$REPO_ROOT"

echo "Parsing XBE metadata..."
"$PYTHON" -m tools.xbe_parser "$XBE_PATH" --json "$XBE_JSON" --quiet

SEED_PATH="$MANUAL_SEEDS"
CONVERGED=0

for PASS in $(seq 1 "$MAX_PASSES"); do
    echo ""
    echo "Analysis pass $PASS of $MAX_PASSES..."
    INPUT_SEED_HASH="$("$PYTHON" -c "import hashlib,sys; print(hashlib.sha256(open(sys.argv[1],'rb').read()).hexdigest())" "$SEED_PATH")"

    "$PYTHON" -m tools.disasm "$XBE_PATH" \
        -o "$DISASM_ROOT" \
        --analysis-json "$XBE_JSON" \
        --extra-sections "XMV,XACTENG,D3D,XGRPH,DSOUND,WMADEC,XPP,DOLBY" \
        --seed-functions "$SEED_PATH" \
        --protected-seed-functions "$MANUAL_SEEDS" \
        --force

    "$PYTHON" -m tools.func_id "$XBE_PATH" \
        --functions "$DISASM_ROOT/functions.json" \
        --strings "$DISASM_ROOT/strings.json" \
        --xrefs "$DISASM_ROOT/xrefs.json" \
        -o "$FUNC_ID_ROOT"

    "$PYTHON" - "$DISASM_ROOT/functions.json" "$FUNC_ID_ROOT/identified_functions.json" "$MANUAL_SEEDS" "$MERGED_SEEDS" <<'PY'
import json, sys

funcs_path, id_path, manual_path, out_path = sys.argv[1:5]
with open(funcs_path, "r", encoding="utf-8") as f:
    funcs = json.load(f)
with open(id_path, "r", encoding="utf-8") as f:
    identified = json.load(f)
with open(manual_path, "r", encoding="utf-8") as f:
    manual = json.load(f)

seen = set()
merged = []
for src in (manual, identified, funcs):
    items = src.values() if isinstance(src, dict) else src
    for item in items:
        addr = item.get("address") or item.get("start") if isinstance(item, dict) else item
        if addr is None:
            continue
        key = addr.lower() if isinstance(addr, str) else hex(int(addr))
        if key not in seen:
            seen.add(key)
            merged.append(item)

with open(out_path, "w", encoding="utf-8") as f:
    json.dump(merged, f, indent=2)

print(f"Detected {len(funcs)} functions and retained {len(merged)} entry seeds.")
PY

    OUTPUT_SEED_HASH="$("$PYTHON" -c "import hashlib,sys; print(hashlib.sha256(open(sys.argv[1],'rb').read()).hexdigest())" "$MERGED_SEEDS")"
    if [ "$OUTPUT_SEED_HASH" = "$INPUT_SEED_HASH" ]; then
        CONVERGED=1
        break
    fi
    SEED_PATH="$MERGED_SEEDS"
done

if [ "$CONVERGED" -eq 0 ]; then
    echo "Warning: Function discovery did not converge after $MAX_PASSES passes." >&2
fi

if [ -d "$GENERATED_ROOT" ]; then
    if [ -n "$(ls -A "$GENERATED_ROOT" 2>/dev/null || true)" ]; then
        echo "Archiving generated-tree provenance before replacement..."
        "$PYTHON" "$SCRIPT_DIR/Archive-GeneratedProvenance.py" \
            --generated-root "$GENERATED_ROOT" \
            --repo-root "$REPO_ROOT" \
            --port-root "$PORT_ROOT" \
            --xbe "$XBE_PATH" \
            --archive-root "$REPO_ROOT/artifacts/provenance/generated-trees"
    fi
    rm -f "$GENERATED_ROOT"/*
fi

echo ""
echo "Lifting functions to generated C..."
"$PYTHON" -m tools.recomp "$XBE_PATH" \
    --all \
    --split 1000 \
    --function-range 0x00110D00:0x00110D5B \
    --function-range 0x0014FF00:0x0015009E \
    --function-range 0x001B10B0:0x001B169F \
    --function-range 0x001B1BA0:0x001B27E8 \
    --function-range 0x001B9EB0:0x001BAC1A \
    --function-range 0x000658B0:0x00065AA5 \
    --function-range 0x0008DB70:0x0008DC9D \
    --function-range 0x000CB120:0x000CB4DC \
    --function-range 0x000DFF60:0x000E0097 \
    --function-range 0x0014F720:0x0014FEDE \
    --function-range 0x0018D2D0:0x0018D45E \
    --function-range 0x001DAFA0:0x001DB0C5 \
    --function-range 0x001DCF00:0x001DCF40 \
    --function-range 0x001C53F0:0x001C5999 \
    --function-range 0x002318A2:0x00231B06 \
    --function-range 0x002965F0:0x00296B47 \
    --function-range 0x000330A0:0x00033457 \
    --function-range 0x00108A00:0x00108E7D \
    --function-range 0x00145460:0x001455D2 \
    --function-range 0x00162610:0x00162652 \
    --function-range 0x00167E40:0x00168016 \
    --gen-dir "$GENERATED_ROOT" \
    --manual-function 0x000112B0 \
    --manual-function 0x00178870 \
    --manual-function 0x001E26E0 \
    --manual-function 0x001E89E0 \
    --manual-function 0x001E91ED \
    --manual-function 0x001F9D70 \
    --manual-function 0x001F9DA0 \
    --manual-function 0x001F9DE0 \
    --manual-function 0x0022B150 \
    --manual-function 0x0022B178 \
    --manual-function 0x0022DDA4 \
    --manual-function 0x0022E51F \
    --manual-function 0x0022E713 \
    --manual-function 0x0022F49E \
    --manual-function 0x0022F51C \
    --manual-function 0x0022F5A7 \
    --manual-function 0x0022F6A5 \
    --manual-function 0x0022F7C6 \
    --manual-function 0x0022F9BC \
    --manual-function 0x0022FA9E \
    --disasm-dir "$DISASM_ROOT" \
    --func-id-dir "$FUNC_ID_ROOT" \
    --manual-function 0x0023BE3C \
    --manual-function 0x002A6713 \
    -o "$RECOMP_ROOT"

"$PYTHON" "$SCRIPT_DIR/Patch-Generated.py" "$GENERATED_ROOT"

"$PYTHON" -c "import json,sys; s=json.load(open(sys.argv[1])); print(f'Lift complete: {s[\"translated\"]}/{s[\"total\"]} functions, {s[\"failed\"]} failures, {s[\"unresolved_stubs\"]} unresolved direct targets.')" "$RECOMP_ROOT/summary.json"
