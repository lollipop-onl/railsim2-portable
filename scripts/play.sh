#!/usr/bin/env bash
set -euo pipefail

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$root"
language=jp
if [[ "${1:-}" == jp || "${1:-}" == en ]]; then
  language="$1"
  shift
fi
if [[ $# -gt 1 || ( $# -eq 1 && "$1" != -win ) ]]; then
  echo "Usage: $0 [jp|en] [-win]" >&2
  exit 2
fi

if [[ "$(uname -s)" == Darwin ]]; then
  data_home="$HOME/Library/Application Support"
  if command -v brew >/dev/null; then
    export CMAKE_PREFIX_PATH="$(brew --prefix)${CMAKE_PREFIX_PATH:+:$CMAKE_PREFIX_PATH}"
  fi
else
  data_home="${XDG_DATA_HOME:-$HOME/.local/share}"
fi
cmake --preset runtime
for feature in SDL2 OPENGL PNG FREETYPE; do
  if ! grep -q "^RS2_HAVE_${feature}:BOOL=ON$" build/runtime/CMakeCache.txt; then
    echo "Missing runtime dependency: $feature. See README.md for installation." >&2
    exit 1
  fi
done
cmake --build --preset runtime --target railsim2

# A layout or plugin edited by the player must survive rebuilds and upgrades.
if [[ -z "${RS2_DATA_DIR:-}" ]]; then
  export RS2_DATA_DIR="$data_home/railsim2-portable/$language/RailSim2"
  if [[ ! -e "$RS2_DATA_DIR" ]]; then
    cmake "-DSOURCE=$root/Distribution/$language/RailSim2" "-DDEST=$RS2_DATA_DIR" \
      -P port/prepare_data.cmake
  fi
fi
if [[ ! -f "$RS2_DATA_DIR/Language.txt" ]]; then
  echo "Missing Language.txt in $RS2_DATA_DIR" >&2
  exit 1
fi
echo "RailSim2 data: $RS2_DATA_DIR"
exec "$root/build/runtime/railsim2" "$@"
