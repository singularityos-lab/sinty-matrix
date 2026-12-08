#!/bin/sh
set -eu

archive=$1
output=$2
sdk=$(cd "$(dirname "$archive")/.." && pwd -P)
source=$(cd "$(dirname "$0")" && pwd -P)
output_dir=$(cd "$(dirname "$output")" && pwd -P)
work=$(mktemp -d "$output_dir/uno-q.XXXXXX")
trap 'rm -rf "$work"' EXIT

"${CLANG:-clang}" --target=thumbv8m.main-none-eabi -mcpu=cortex-m33 -fuse-ld=lld \
    -ffreestanding -fdata-sections -ffunction-sections -nostdlib -Os -std=c11 \
    -I"$sdk/include" -Wl,-T,"$source/link.ld",-e,reset,--gc-sections \
    "$source/native/startup.c" "$source/native/board.c" "$source/native/display.c" "$source/native/runtime.c" \
    "$archive" -o "$work/uno-q.elf"
"${OBJCOPY:-llvm-objcopy}" -O binary "$work/uno-q.elf" "$output"
