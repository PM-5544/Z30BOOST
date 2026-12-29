set -eu
arm-none-eabi-gcc -mcpu=cortex-a7 -mthumb -mfloat-abi=soft -Os -fpie \
  -ffreestanding -fno-builtin -fno-unwind-tables -fno-asynchronous-unwind-tables \
  -nostdlib -Wall -Wextra -Werror \
  -Wl,--emit-relocs,-e,observer_action -T /mnt/d/project/Z30/c30-two-frame-a2/v11.2/observer.ld \
  patch.c -o patch.elf
arm-none-eabi-readelf -r patch.elf > reloc.txt
if grep -E 'R_ARM_(ABS|TARGET1|GOT)' reloc.txt; then exit 1; fi
arm-none-eabi-objcopy -O binary patch.elf patch.code
arm-none-eabi-nm -n patch.elf > symbols.txt
