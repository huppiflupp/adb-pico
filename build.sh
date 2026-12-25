#!/bin/bash
# build.sh: test on the PC, then build/adbpico.uf2 in a container (podman build -t localhost/pico-sdk .)
set -e; cd "$(dirname "$0")"; mkdir -p build; gcc -O1 -Wall -Wno-misleading-indentation -o build/test test.c adb.c; build/test | grep -v "^ok\|^--"
podman run --rm --security-opt label=disable -v "$PWD":/w localhost/pico-sdk sh -c 'cmake -G Ninja -S /w -B /w/build/pico >/dev/null && ninja -C /w/build/pico' | tail -3; cp build/pico/adbpico.uf2 build/; ls -l build/adbpico.uf2
