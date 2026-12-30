#!/bin/bash
set -eu; cd "$(dirname "$0")"; mkdir -p out
x86_64-w64-mingw32-gcc -O2 -s -Wall -Wextra -Wno-unused-function -Wno-misleading-indentation -ffreestanding -fno-builtin -fno-stack-protector -fno-tree-loop-distribute-patterns -fno-ident -fno-strict-aliasing -mno-stack-arg-probe \
  -shared -nostdlib -nostartfiles -Wl,-e,DllMain -Wl,--dynamicbase,--nxcompat,--high-entropy-va -Wl,--no-insert-timestamp -Wl,--image-base,0x2a90b0000 ${2:-} -o "${1:-out/KCDVoxelGI.asi}" kcd_voxelgi.c -lkernel32 -luser32
ls -l "${1:-out/KCDVoxelGI.asi}"; sha256sum "${1:-out/KCDVoxelGI.asi}" | cut -c1-12
