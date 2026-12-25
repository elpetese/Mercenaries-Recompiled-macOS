#!/usr/bin/env bash
set -euo pipefail

# Configure and build Mercenaries Recompiled on macOS (Apple Silicon + Metal)
# using apexJCL/xboxrecomp as the runtime toolkit.

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PORT_ROOT="$(cd "$SCRIPT_DIR/.." && pwd)"
REPO_ROOT="$(cd "$PORT_ROOT/../.." && pwd)"

XBOXRECOMP_APEX_DIR="${XBOXRECOMP_DIR:-$REPO_ROOT/../xboxrecomp-apex}"
BUILD_DIR="${BUILD_DIR:-$REPO_ROOT/build/mercenaries-macos}"
BUILD_TYPE="${BUILD_TYPE:-Release}"

if [ "$(uname -s)" != "Darwin" ]; then
    echo "Warning: This script targets macOS (Darwin). Current OS: $(uname -s)" >&2
fi

if [ ! -d "$XBOXRECOMP_APEX_DIR" ]; then
    echo "Cloning apexJCL/xboxrecomp into $XBOXRECOMP_APEX_DIR..."
    git clone --depth 1 https://github.com/apexJCL/xboxrecomp.git "$XBOXRECOMP_APEX_DIR"
fi

if [ ! -f "$PORT_ROOT/src/recomp/gen/recomp_funcs.h" ]; then
    echo "Error: Generated C sources not found under $PORT_ROOT/src/recomp/gen/." >&2
    echo "Run ./ports/mercenaries/scripts/recompile-macos.sh /path/to/extracted-game first." >&2
    exit 1
fi

OPENSSL_ROOT=""
if command -v brew >/dev/null 2>&1; then
    OPENSSL_ROOT="$(brew --prefix openssl@3 2>/dev/null || true)"
fi

CMAKE_ARGS=(
    -S "$PORT_ROOT"
    -B "$BUILD_DIR"
    -G Ninja
    "-DCMAKE_BUILD_TYPE=$BUILD_TYPE"
    "-DXBOXRECOMP_DIR=$XBOXRECOMP_APEX_DIR"
)

if [ -n "$OPENSSL_ROOT" ]; then
    CMAKE_ARGS+=("-DOPENSSL_ROOT_DIR=$OPENSSL_ROOT")
fi

cmake "${CMAKE_ARGS[@]}"
cmake --build "$BUILD_DIR" --parallel
