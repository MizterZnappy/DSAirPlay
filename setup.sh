#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
mkdir -p build
image=$(cat toolchain.txt)
docker image inspect "$image" >/dev/null 2>&1 || docker pull "$image"
fetch_source() {
    local dest=$1 repo=$2 revision=$3
    if [[ ! -e "$dest" ]]; then
        git init -q "$dest"
    fi
    if ! git -C "$dest" rev-parse --verify HEAD >/dev/null 2>&1; then
        git -C "$dest" fetch --depth=1 "https://github.com/$repo.git" "$revision"
        git -C "$dest" checkout -q --detach FETCH_HEAD
    fi
    [[ $(git -C "$dest" rev-parse HEAD) == "$revision" ]]
    git -C "$dest" diff --quiet HEAD
}
fetch_source build/template PabloMK7/CTRPluginFramework-BlankTemplate 4ce57755ff7493203c80b74916d81855f37f41c1
fetch_source build/tj libjpeg-turbo/libjpeg-turbo 7723f50f3f66b9da74376e6d8badb6162464212c
fetch_source build/h264 lieff/minih264 5d2b0058143ae225a7eb9664bba1f7324ab4a098
if [[ ! -x build/tools/cmake/data/bin/cmake ]]; then
    python3 -m pip install --no-cache-dir --target build/tools cmake==3.31.6
fi
build/tools/cmake/data/bin/cmake -S build/tj -B build/testlib -DWITH_SIMD=OFF -DENABLE_SHARED=OFF
make -C build/testlib turbojpeg-static -j4
