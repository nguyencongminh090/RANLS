#!/usr/bin/env bash
# Pull, rebuild and reinstall the local app (Linux). PREFIX overrides ~/.local.
set -euo pipefail

cd "$(dirname "${BASH_SOURCE[0]}")"
PREFIX="${PREFIX:-$HOME/.local}"

# A branch with no upstream has nothing to pull.
if git rev-parse --abbrev-ref '@{upstream}' >/dev/null 2>&1; then
  git pull --ff-only
fi

./build.sh "$PWD/build_cmd"
cmake --install build_cmd --prefix "$PREFIX"
echo "Installed to $PREFIX. Restart RANLS if it is running."
