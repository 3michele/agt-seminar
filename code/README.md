# Matrix game experiments: E1, E2, and E3

This directory contains the classical multiplicative weights implementation
for two-player zero-sum matrix games, experiment scripts, and six figures in
PDF and PNG formats.

## Build and verify

Requirements: Linux or another POSIX system, a C++23 compiler, GNU Make, and
Python 3.10 or later. The C++ programs need no external libraries.

```bash
make -j4
make check syntax   # Checks that do not require archived data.
make verify         # Full verification; requires the local results archive.
```

The results archive (`results/`) is not distributed with the repository
(see `.gitignore`). Without it, `check` and `syntax` still run; `smoke`,
`validate`, `verify`, `analyze`, `figures`, and `log` do not.

`make verify` runs these checks without changing the saved measurements:

| Target | Checks |
|---|---|
| `check` | Score updates, query counts, input families, sampling, first crossings, and iteration caps in float64 and float32 |
| `smoke` | Small archived trajectory replays and command-line checks |
| `syntax` | Python and shell syntax |
| `validate` | All 9,720 archived raw CSV files |

These checks and `make analyze` use only the Python standard library.
Figure and log generation need additional packages:

```bash
python3 -m venv .venv
source .venv/bin/activate
python -m pip install -r requirements.txt
```

Use `make help` to list targets or `PYTHON=/path/to/python` to select Python.

## Experiments and results

Alice maximizes the payoff and Bob minimizes it. For payoff matrix `A` and
strategies `x` and `y`, the accuracy measure is:

```text
gap(x, y) = max(A*y) - min(A^T*x)
```

The target is `gap <= eps`. All reported matrices are square.

| Experiment | Measurement | Recorded outcome |
|---|---|---|
| E1 | Gap at the fixed iteration horizon, regardless of earlier success | All 16,800 outcomes across 168 configurations met the target |
| E2 | Queries at that horizon, compared with `2*n*T_delta` | All 88 configurations matched the formula |
| E3 | First iteration `tau >= 1` meeting the target, and queries `2*n*tau` | All 10,080 trajectories across 132 configurations met the target |

Input families are `uniform` (independent entries uniform on `[-1, 1]`),
`rademacher` (independent, equally likely `-1` or `1`), and `planted` (a pure
saddle point of value `0.25`).

| Experiment | Dimension `n` | Families | Trials per configuration |
|---|---|---|---|
| E1 | 16, 64, 256, 512, 1024, 2048, 4096 | All three | 100 |
| E2 | Powers of two from 32 to 32768 | Uniform | 1 |
| E3 | Powers of two from 32 to 4096 | All three | 100 |
| E3 | 8192 / 16384 / 32768 | All three | 25 / 10 / 5 |

All experiments use `eps` in `{0.4, 0.3, 0.2, 0.1}` and `eta = eps/4`.
E1 and E2 use failure probability `delta` in `{0.1, 0.05}` and horizon:

```text
T_delta = ceil(16 * eps^(-2) * ln(n^2/delta))
```

Here `ln` is the natural logarithm. E3 stops at the first successful iteration
or at the cap of `100*T_0.05`. Delta only sets the fixed horizons. A record with
`tau = 0` means no success before the cap; no archived run reached it.

## Algorithm and query counts

Each iteration samples both actions using the current scores, adds `eta` to
their coordinates in `X` and `Y`, then reads one column and one row to update
`U = A*Y` and `V = -A^T*X`. Sampling uses `exp(U)` and `exp(V)`, with each
maximum subtracted before exponentiation to avoid overflow. After iteration `t`:

```text
x = X / (t*eta)
y = Y / (t*eta)
gap = (max(U) + max(V)) / (t*eta)
```

Each iteration counts `2*n` entry queries, including repeated reads and the
row-column intersection twice. The gap check needs no extra queries. Direct
validation has a separate counter; matrix construction, storage preparation,
and plotting are excluded. Some timings include validation and do not
establish a runtime speedup.

## Run experiments

The build produces `main` for fixed-horizon E1/E2 runs and matrix export,
`augmented` and `augmented_large` for joint E1/E3 or adaptive E3 runs, and
the test programs `crosscheck` and `adaptive_checks`.

### Individual runs

Both augmented programs take positional arguments:

```text
MODE FAMILY N EPS TRIAL MATRIX_SEED ALGO_SEED DIRECT_CHECK
```

`MODE` is `joint` or `adaptive`; `FAMILY` is one of the three families above.
`N` is a positive dimension, `EPS` is in `(0, 1]`, `TRIAL` starts at zero,
and both seeds are unsigned 64-bit integers. `DIRECT_CHECK` is `1` to enable
direct validation or `0` to disable it. `augmented_large` also accepts
`EPS=all`: four accuracy runs share one matrix and use separate algorithm seeds.

Joint mode records both E1 horizons and the first E3 success. It runs through
`T_0.05` and continues up to the cap if needed to find a success. Adaptive mode
stops at the first success or the cap.

```bash
mkdir -p results/examples
./augmented joint uniform 512 0.3 0 42 99 1 > results/examples/joint.csv
./augmented adaptive planted 64 0.2 0 42 99 1 > results/examples/adaptive.csv
./augmented_large adaptive rademacher 128 all 0 42 99 1 > results/examples/four.csv

./main --experiment e1 --family uniform --m 64 --n 64 \
       --eps 0.4,0.3,0.2,0.1 --delta 0.1,0.05 --trials 100 \
       --out results/examples/fixed.csv
```

Run `./main --help` for E2, matrix export, and other options. Its CSV field
`rho` and option `--rho` both mean delta. It also supports rectangular inputs.

### Experiment grids

Build first, then inspect a schedule or collect new data:

```bash
python3 scripts/run_augmented_grid.py --dry-run
python3 scripts/run_augmented_grid.py --output-dir results/small_fresh --limit 12
python3 scripts/run_augmented_grid.py --output-dir results/fresh_runs --workers 4

python3 scripts/run_fixed_grid.py e1 --dry-run
python3 scripts/run_fixed_grid.py e1 --smoke
python3 scripts/run_fixed_grid.py e2
```

The augmented runner uses `results/runs` by default, validates existing files,
and runs missing jobs. Use a new output directory to rerun everything;
`--small-only` excludes `n >= 8192`. The fixed runner uses
`results/fresh_fixed`, refuses to overwrite files, and accepts `--smoke` for
either experiment. Omit that flag for a full grid.

Analysis uses the expected grid in `results/runs` and historical aggregates;
new outputs elsewhere do not change the summaries. The fixed runner uses the
original driver's seeds and CSV format. The augmented runner uses SHA-256
seeds and tagged `RUN`/`POINT` records.

### Independent accuracy check

This optional SciPy check solves both players' linear programs to verify payoff
bounds. Use an E1 CSV from `main`, with dimensions at most 400:

```bash
python -m pip install -r requirements-lp.txt
python scripts/lp_gate.py results/fresh_fixed/e1_planted_n16.csv --binary ./main
```

The E1 smoke grid produces this input. The check rejects tagged trajectories
and summaries. Empirical success rates alone do not establish the theorem's
probability guarantee or an implementation error.

## Rebuild analysis and figures

With the complete results archive:

```bash
make validate   # Check raw trajectories.
make analyze    # Rebuild summary/trial CSVs, checkpoints, and summary.json.
make figures    # Export six PDF/PNG pairs to figures/.
make log        # Write the annotated results.txt log.
```

These commands use saved measurements. Analysis validates the archive before
writing tables. Figures and logs need the Python packages above. Review
regenerated outputs; figure metadata can vary between environments.

## Memory, precision, and reproducibility

Full grids take substantial time and storage. Matrices need about 4 GiB at
`n = 16384` (two float64 copies) and `n = 32768` (one float32 copy).
Float64 copies larger than 2 GiB use temporary memory-mapped files in `/tmp`.
Large jobs run sequentially; ensure enough memory and `/tmp` space.

Scores and gaps use float64. Payoffs use float64 below `n = 32768`, then
float32. `AGT_COMPACT_MATRIX=1` forces float32 for development; leave it unset
when reproducing smaller runs. Float32 rounding changes a fixed strategy
pair's gap by at most `2^-24`; Rademacher and planted saddle values are exact.

The generator is `std::mt19937_64`. Raw records include both seeds. Exact replay
also needs compatible C++ random distributions and floating-point behavior;
timings depend on the machine.

## Source layout

| Path | Contents |
|---|---|
| `src/algorithm.cpp` | Sampling, score updates, and stopping rules |
| `src/experiment_driver.cpp` | Joint/adaptive runs and raw output |
| `src/matrix.cpp`, `src/validation.cpp` | Storage, query counters, and direct gap checks |
| `include/` | Public C++ interfaces |
| `scripts/` | Runners, validation, analysis, and plotting |
| `figures/` | Final plots (PDF and PNG) |
