# Pedal tools and firmware measurements

These are two independent changes. The CLI controls import the original and revised tools from the two pinned trees. The firmware test changes the Make job count, with dependencies, command flags and compiler fixed.

## Test sources

The table links to the source under test, the workflow that runs it and its logs. Each workflow commit is a child of the source commit. The first parent of the source is the control at `4ab84dfea8fbb4399c83f6ecb81f89c542e2fb91`. The benchmark files stay on the fork. The PR contains only the product or CI change and its own tests or documentation.

| Test | Source | Recipe | Logs |
|---|---|---|---|
| cli-inputs | [568d4d1](https://github.com/Majkey25/t3k-diy-pedal/tree/568d4d1a048afbfda9732752846edc4384e34395) | [e78c1fa](https://github.com/Majkey25/t3k-diy-pedal/blob/e78c1fa407481d54caf5625244058e2759314e2f/.github/workflows/cli-inputs-27b.yml) | [Run 52105675708](https://github.com/Majkey25/t3k-diy-pedal/actions/runs/52105675708) |
| cli-numpy | [568d4d1](https://github.com/Majkey25/t3k-diy-pedal/tree/568d4d1a048afbfda9732752846edc4384e34395) | [c4a47b3](https://github.com/Majkey25/t3k-diy-pedal/blob/c4a47b3f1c43131899344f2879d94c05af6b78fb/.github/workflows/cli-numpy-27b.yml) | [Run 52105068211](https://github.com/Majkey25/t3k-diy-pedal/actions/runs/52105068211) |
| cli-banks | [568d4d1](https://github.com/Majkey25/t3k-diy-pedal/tree/568d4d1a048afbfda9732752846edc4384e34395) | [af20fa8](https://github.com/Majkey25/t3k-diy-pedal/blob/af20fa871150d9c1ba5686748b5e19152a91a72d/.github/workflows/cli-banks-27b.yml) | [Run 52104505303](https://github.com/Majkey25/t3k-diy-pedal/actions/runs/52104505303) |
| firmware-speed | [4171a88](https://github.com/Majkey25/t3k-diy-pedal/tree/4171a88e5991fcf7a2e1385d67111057ea626b31) | [3f28616](https://github.com/Majkey25/t3k-diy-pedal/blob/3f286168fc755545cce1890ecdd38e364cbb39ab/.github/workflows/firmware-speed-27b.yml) | [Run 52103912206](https://github.com/Majkey25/t3k-diy-pedal/actions/runs/52103912206) |

To repeat a test, fetch the fork branch `benchmarks/tuner-tools-27` with its history and check out the recipe commit by SHA. Follow its checkout and build steps on the indicated operating system. Some jobs check out the parent revision for the build. Only run the commands for the job of interest. The temporary trigger branches have been retired. Timing on shared machines varies.

## Cabinet IR import

[Results in microseconds](cli.csv) · [One and four preset script](https://github.com/Majkey25/t3k-diy-pedal/tree/e78c1fa407481d54caf5625244058e2759314e2f/compare_cli.py) · [Short and long stereo script](https://github.com/Majkey25/t3k-diy-pedal/tree/c4a47b3f1c43131899344f2879d94c05af6b78fb/compare_cli.py)

- The scripts compare both readers against the original and a signed little-endian decoder. Each reader has 120 checks for 1, 2, 3 or 6 channels, WAVE_FORMAT_EXTENSIBLE, PCM, signed boundary values and incomplete frames. They also compare 500 synthetic preset banks.
- Each process measurement packs a prebuilt 7,980-byte synthetic payload with a valid NAMB magic number and one synthetic 24-bit 48 kHz WAV, reused for four slots where indicated. This tests the bank layout, not inference. The scripts compare independent output files. They check that the minimum-phase step runs once per preset with NumPy 2.4.2 and is skipped with Python's `-S`. That flag also skips site initialization.
- Each row gives the two median times per call and the median of the paired control/candidate ratios. The two sides alternate order. The outer samples are sorted ratios at offsets floor(n/10) from either end. They describe variation, not confidence intervals. The first two pairs are warmups. Each decoder and packer case uses 25 measured pairs. The CLI cases use 11 or 13 fresh process pairs. Process timing includes file operations and interpreter startup. The 13-pair test removes the prior output before each invocation.
- The memory columns give one separate peak of allocations tracked by `tracemalloc` for the individual operation, in bytes. Empty fields mean unmeasured. They do not measure process RSS.
- The earlier `cli-banks` run supplies decoder and bank measurements only. Its command-line test reused an output filename. The other two runs use independent filenames.

## Firmware

[Times in seconds](firmware.csv) · [Exact commands](https://github.com/Majkey25/t3k-diy-pedal/blob/3f286168fc755545cce1890ecdd38e364cbb39ab/.github/workflows/firmware-speed-27b.yml)

The four-core Linux runner ran three trials of each scheduling mode. Each trial starts with a clean release build. It moves the image aside, cleans just the application and builds the logging image. Both configurations match their respective serial control in all trials. More parallel work reduces elapsed time and increases the sum of user and system CPU time. No board, deployment or device timing is involved.

| Image | Bytes | SHA-256 |
|---|---:|---|
| Release | 152,456 | `6aeb1bea3b56e9d512a2e89620b6d054bfff916805dff3a6deb65d062e9a2b56` |
| Logging | 157,872 | `d67789f0938471f2493d5ca4bfdb54bed55753512b997ad87c34c55937c77df6` |
