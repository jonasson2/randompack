#!/bin/sh
set -eu
SCRIPT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
REPO_ROOT=$(dirname "$SCRIPT_DIR")
cd "$REPO_ROOT"

case "$*" in
  "") setup=normal ;;
  -q) setup=quick ;;
  -c) setup=comprehensive ;;
  *) echo "Usage: $0 [-q | -c]" >&2; exit 2 ;;
esac

echo RUNNING C AND FORTRAN TESTS
meson test -C build --setup "$setup" --print-errorlogs

if [ "$setup" = comprehensive ]; then
  echo RUNNING C TESTS WITH ADDRESS AND UNDEFINED BEHAVIOR SANITIZERS
  san_dir=build/sanitizers
  if [ ! -f "$san_dir/build.ninja" ]; then
    meson setup "$san_dir" --buildtype=debugoptimized \
      -Db_sanitize=address,undefined -Db_lundef=false \
      -Dbuild_examples=false -Dbuild_benchmarks=false \
      -Dbuild_fortran_interface=false -Dbuild_buf8_tests=false
  fi
  UBSAN_OPTIONS="${UBSAN_OPTIONS:+$UBSAN_OPTIONS:}halt_on_error=1" \
    meson test -C "$san_dir" normal-tests --print-errorlogs
fi

echo RUNNING PYTHON TESTS
(
  if [ -z "${VIRTUAL_ENV:-}${CONDA_PREFIX:-}" ] && [ -x .venv/bin/python ]; then
    PATH="$REPO_ROOT/.venv/bin:$PATH"
  fi
  # The editable install rebuilds the extension on import.
  python -c 'import pathlib, randompack
if not pathlib.Path(randompack.__file__).samefile("python/randompack/__init__.py"):
    raise SystemExit("Install this checkout in editable mode (see DEVELOPMENT.md).")'
  python -m pytest -q python/tests
  python tests/test_release.py
)

echo RUNNING R TESTS
if [ "$setup" = quick ]; then
  (
    cd r-package
    # pkgbuild watches .c and .h files but misses included .inc files.
    for file in src/*.inc; do
      if [ "$file" -nt src/randompack.o ]; then
        rm -f src/randompack.o src/randompack.so src/randompack.dll
        break
      fi
    done
    Rscript --vanilla -e 'testthat::test_local(reporter = "summary")'
  )
else
  (
    mkdir -p build/r-check
    cd build/r-check
    R CMD build "$REPO_ROOT/r-package"
    R CMD check "randompack_$(cat "$REPO_ROOT/VERSION").tar.gz"
  )
fi

echo RUNNING JULIA TESTS
if [ "$setup" = quick ]; then
  scripts/test-julia.sh
else
  scripts/test-julia.sh --full
fi
