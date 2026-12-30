#!/bin/sh
set -eu
if [ "$#" -ne 3 ]; then
  echo "usage: $0 VERSION PUBLISHER_PRIVATE_KEY OUTPUT.z3pkg" >&2
  exit 2
fi
VERSION=$1
SIGN_KEY=$2
OUTPUT=$3
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/../.." && pwd)
BUILD_DIR=${Z3_BUILD_DIR:-"$ROOT/build"}
MODULE="$BUILD_DIR/plugins/entity-ui-ring/entity-ui-ring.so"
if [ ! -f "$MODULE" ]; then
  echo "missing $MODULE; build target entity-ui-ring first" >&2
  exit 1
fi
python3 "$ROOT/sdk/tools/build-plugin-package.py" entity-ui-ring "$VERSION" \
  "$MODULE" "$OUTPUT" \
  --manifest "$ROOT/plugins/entity-ui-ring/manifest.json" \
  --sign-key "$SIGN_KEY"
