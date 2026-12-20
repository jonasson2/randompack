#!/bin/sh
set -eu
SCRIPT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
cd "$SCRIPT_DIR/.."

# Prefer the local Meson build unless the caller selected a library.
if [ -z "${RANDOMPACK_LIB:-}" ]; then
  for lib in build/src/librandompack.dylib build/src/librandompack.so \
             build/src/randompack.dll build/src/librandompack.dll; do
    if [ -f "$lib" ]; then
      export RANDOMPACK_LIB="$PWD/$lib"
      break
    fi
  done
fi

case "$*" in
  "") set -- --compile=min -O0 ;;
  --full) set -- ;;
  *) echo "Usage: $0 [--full]" >&2; exit 2 ;;
esac
exec julia "$@" --project=Randompack.jl Randompack.jl/test/runtests.jl
