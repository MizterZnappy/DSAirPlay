#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
make test
docker run --rm --network none -v "$PWD:/src" -w /src "$(cat toolchain.txt)" make -B
test "$(head -c4 build/DSAirPlay.3dsx)" = 3DSX
test "$(head -c3 build/DSAirPlay.3gx)" = 3GX
