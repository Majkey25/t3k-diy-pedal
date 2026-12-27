# Performance experiments, 27 December 2026

This branch preserves the harnesses and numerical results for review. The first parent is the upstream base and the other parents are test commits. The source under test is the parent of each test commit. Check out the test commit to inspect its fixtures and use the commands in the linked workflow. Run the tests on the listed source revision. The branch filters only applied to the original jobs.

[Pedal #24](https://github.com/tone-3000/t3k-diy-pedal/pull/24) reduces the work to calculate cabinet IR gain while loading a preset. The [host output](ir-host.txt) includes the original control pair, alternate implementation, input checks and timings. The [firmware output](ir-cortex.txt) records binary sizes, stack data and calibrated QEMU instruction counts. The counts measure the isolated gain calculation. No physical board timing, end-to-end load time or per-sample gain is claimed.

| Comparison | Source | Test commit | Commands | Job logs |
|---|---|---|---|---|
| ir-gain | [6d333cd3](https://github.com/Majkey25/t3k-diy-pedal/tree/6d333cd33213050d521f3d610d129eba3de7fd7b) | [c99d1074](https://github.com/Majkey25/t3k-diy-pedal/tree/c99d10748f85bf4ef1408c10bbe55201e5fcbaf1) | [Workflow](https://github.com/Majkey25/t3k-diy-pedal/blob/c99d10748f85bf4ef1408c10bbe55201e5fcbaf1/.github/workflows/ir-gain-dec27.yml) | [Run](https://github.com/Majkey25/t3k-diy-pedal/actions/runs/52093128546) |
