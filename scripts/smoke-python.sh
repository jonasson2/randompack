#!/bin/sh
# Test one distribution without the checkout or previous installs on the import path.
set -eu
cd "$(dirname "$0")/.."
if [ "$#" -ne 2 ]; then
  echo "Usage: $0 X.Y.Z sdist|testpypi|pypi" >&2
  exit 2
fi
version=$1
case "$2" in
  sdist) archive="$PWD/nogit/release-$version/randompack-$version.tar.gz" ;;
  testpypi) index=https://test.pypi.org/simple/ ;;
  pypi) index=https://pypi.org/simple/ ;;
  *) echo "Expected sdist, testpypi or pypi" >&2; exit 2 ;;
esac

tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
python3 -m venv "$tmp/env"
py="$tmp/env/bin/python"
export PIP_CONFIG_FILE=/dev/null PIP_INDEX_URL=https://pypi.org/simple/
unset PIP_EXTRA_INDEX_URL PIP_FIND_LINKS
if [ "$2" = sdist ]; then
  "$py" -I -m pip install --no-cache-dir "$archive"
else
  "$py" -I -m pip install 'numpy>=1.22' \
    'numpy<2.3; python_version < "3.14" and platform_machine == "aarch64"'
  "$py" -I -m pip install --no-deps --only-binary=:all: --no-cache-dir \
    --index-url "$index" "randompack==$version"
fi
"$py" -I -m pip check
"$py" -I - "$version" <<'PY'
import sys
import numpy as np
import randompack as rp

if rp.__version__ != sys.argv[1]:
    sys.exit(f"Unexpected version {rp.__version__} at {rp.__file__}")
rng = rp.Rng()
rng.seed(123)
x = rng.normal(8)
if x.shape != (8,) or not np.isfinite(x).all() or np.ptp(x) == 0:
    sys.exit("Invalid normal draws")
rng.seed(123)
np.testing.assert_array_equal(rng.normal(8), x)
print("Smoke test passed:", rp.__version__, rp.__file__)
PY
