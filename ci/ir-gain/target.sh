#!/bin/sh
# Build and run the Cortex-M7 check in QEMU. usage: target.sh <dir with base.cpp and cand.cpp>
# The code generation flags are the ones the firmware's make passes for t3k_pedal.cpp.
set -eu
here=$(cd "$(dirname "$0")" && pwd)
gen=$1
flags="-mcpu=cortex-m7 -mthumb -mfpu=fpv5-d16 -mfloat-abi=hard -O2 -Wall -Wno-missing-attributes
 -fasm -fdata-sections -ffunction-sections -ffast-math -fno-exceptions -finline
 -finline-functions-called-once -fshort-enums -fno-move-loop-invariants -fno-unwind-tables -fno-rtti
 -Wno-register -std=gnu++17 -g"
for f in base cand; do
    arm-none-eabi-g++ $flags -fstack-usage -I"$here" -c "$gen/$f.cpp" -o "$gen/$f.o"
done
# The checking code itself must not assume finite maths.
arm-none-eabi-g++ $flags -fno-fast-math -I"$here" -c "$here/target.cpp" -o "$gen/target.o"
arm-none-eabi-g++ -mcpu=cortex-m7 -mthumb -mfpu=fpv5-d16 -mfloat-abi=hard \
    --specs=nano.specs --specs=rdimon.specs -u _printf_float -nostartfiles -T"$here/target.ld" \
    -Wl,--gc-sections "$gen/target.o" "$gen/base.o" "$gen/cand.o" -o "$gen/target.elf"
arm-none-eabi-size "$gen/base.o" "$gen/cand.o"
log=$gen/target.log
timeout 170 qemu-system-arm -M mps2-an500 -nographic -monitor none -serial none \
    -icount shift=0,align=off,sleep=off -semihosting-config enable=on,target=native \
    -kernel "$gen/target.elf" >"$log" 2>&1 || true
cat "$log"
grep -q '^RESULT PASS' "$log"
