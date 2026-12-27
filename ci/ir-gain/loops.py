"""Describe the inner loop of IrGain in a firmware ELF or object file.

usage: loops.py <elf or .o> <source .cpp it was built from> <points x taps per loop pass> [llvm-mca]

The loop is found by its debug line numbers, so this works on the shipped image, where the compiler
has inlined IrGain into its caller. With llvm-mca, the loop also goes through LLVM's Cortex-M7
pipeline model. That is a static estimate without caches, flash or interrupts, not a device timing.
"""
import collections
import pathlib
import re
import subprocess
import sys

elf, source, work = sys.argv[1], pathlib.Path(sys.argv[2]), int(sys.argv[3])
lines = source.read_text(encoding="utf-8").splitlines()
first = next(i for i, t in enumerate(lines, 1) if t.startswith("static constexpr float kIrBandLoHz"))
last = next((i for i, t in enumerate(lines, 1) if i > first and t.startswith("// ── Model loading")), len(lines))

dump = subprocess.run(["arm-none-eabi-objdump", "-d", "-l", "--no-show-raw-insn", elf],
                      check=True, capture_output=True, text=True, encoding="utf-8", errors="replace").stdout
code, here = [], 0  # (address, mnemonic, operands, source line)
for text in dump.splitlines():
    if m := re.match(r"\S.*[/\\]?" + re.escape(source.name) + r":(\d+)", text):
        here = int(m[1])
    elif re.match(r"\S+.*:\d+", text):
        here = 0
    elif m := re.match(r"\s*([0-9a-f]+):\t(\S+)\t?([^@;]*)", text):
        code.append((int(m[1], 16), m[2], m[3].strip(), here))

loops = []
index = {}
for at, (addr, op, args, _) in enumerate(code):
    if addr == 0 or (code[at - 1][0] >= addr):
        index = {}  # a new section of an object file
    index[addr] = at
    if op.startswith("b") and op.split(".")[0] not in ("bl", "blx", "bx", "bic", "bfi", "bfc", "bkpt"):
        if (m := re.match(r"([0-9a-f]+)\b", args)) and int(m[1], 16) in index:
            body = code[index[int(m[1], 16)]:at + 1]
            wide = [i for i in body if ".f64" in i[1] and first <= i[3] < last]
            if len(wide) >= 4 and not any(i[1] in ("bl", "blx") for i in body):
                loops.append(body)
assert loops, "no IrGain loop found"
body = min(loops, key=len)

ops = collections.Counter(re.sub(r"\.(n|w)$", "", i[1]) for i in body)
stack = sum("[sp" in i[2] for i in body)
print(f"LOOP {elf}: instructions={len(body)} points_x_taps={work} instructions_per_point_tap={len(body) / work:.3f} "
      f"stack_accesses={stack}")
print("  " + " ".join(f"{k}={v}" for k, v in ops.most_common()))
if len(sys.argv) > 4:
    asm = []
    for at, (_, op, args, _) in enumerate(body):
        if "<" in args:  # a branch: back to the top at the end, otherwise out of the loop
            args = "loop" if at == len(body) - 1 else "out"
        asm.append(f"{op} {args}")
    mca = subprocess.run([sys.argv[4], "-mtriple=thumbv7em-none-eabihf", "-mcpu=cortex-m7", "-iterations=200"],
                         input="\n".join([".syntax unified", "loop:", *asm, "out:", ""]), capture_output=True, text=True)
    if mca.returncode:
        sys.exit(f"  llvm-mca could not read the loop:\n{mca.stderr}")
    cycles = int(re.search(r"Total Cycles:\s+(\d+)", mca.stdout)[1]) / 200
    print(f"  LLVM Cortex-M7 model: cycles_per_pass={cycles:.1f} cycles_per_point_tap={cycles / work:.2f} "
          f"loop_total_for_4096_taps={cycles / work * 64 * 4096 / 1e6:.2f}M")
