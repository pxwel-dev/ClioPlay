#!/bin/bash
ROOT="$(cd -- "$(dirname -- "$0")" && pwd -P)" || exit 1
# Keep a single launcher implementation in the release root.
exec /bin/bash "$ROOT/Install.sh" "$@"
