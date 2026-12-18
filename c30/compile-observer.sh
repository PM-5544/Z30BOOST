#!/bin/bash
set -euo pipefail
cd -- "$(dirname -- "$0")"
ld=observer.ld
if [[ ${CAPTURE_FRAMES:-2} == 20 ]]; then
  cd v11
  ld=../observer.ld
fi
mkdir -p build
arm-none-eabi-gcc -mcpu=cortex-a15 -mthumb -mfloat-abi=soft -Os -fpie \
  -ffreestanding -fno-builtin -fno-unwind-tables -fno-asynchronous-unwind-tables \
  -nostdlib -Wall -Wextra -Werror -DTWOF_PREPARE_B="${TWOF_PREPARE_B:-1}" -DCAPTURE_FRAMES="${CAPTURE_FRAMES:-2}" -DC30_EXPOSURE="${C30_EXPOSURE:-0}" -DC30_AUTO="${C30_AUTO:-0}" -DPLAIN_NEF="${PLAIN_NEF:-0}" -DNATIVE_NEF="${NATIVE_NEF:-0}" -Wl,--emit-relocs -DC30_MIPU="${C30_MIPU:-0}" -DC30_STRIPES="${C30_STRIPES:-0}" -T "$ld" observer.c -o build/observer.elf
arm-none-eabi-readelf -r build/observer.elf > build/relocations.txt
if grep -E 'R_ARM_(ABS|TARGET1|GOT)' build/relocations.txt; then exit 1; fi
arm-none-eabi-objcopy -O binary build/observer.elf build/observer.code
arm-none-eabi-nm -n build/observer.elf > build/symbols.txt
arm-none-eabi-objdump -dr build/observer.elf > build/observer.disasm
