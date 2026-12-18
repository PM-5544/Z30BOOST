set -eu
arm-none-eabi-gcc -mcpu=cortex-a7 -mthumb -mfloat-abi=soft -Os -fpie -ffreestanding -fno-builtin -fno-unwind-tables -fno-asynchronous-unwind-tables -nostdlib -Wall -Wextra -Werror -Wl,--emit-relocs,-e,action -T ../../../c30/observer.ld -include inputs.h ../../"$1"/bench.c -o bench.elf
arm-none-eabi-readelf -r bench.elf > reloc.txt
if grep -E 'R_ARM_(ABS|TARGET1|GOT)' reloc.txt; then exit 1; fi
arm-none-eabi-objcopy -O binary bench.elf bench.code
arm-none-eabi-nm -n bench.elf > symbols.txt
