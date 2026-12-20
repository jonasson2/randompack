#!/bin/sh
set -eu
exec python3 "$(dirname "$0")/release.py" set-version "$@"
