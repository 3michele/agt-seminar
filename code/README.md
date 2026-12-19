# Matrix game experiments: E1, E2, and E3

Implementation of the classical multiplicative weights algorithm for two-player zero-sum
matrix games, with auxiliary scripts and figures.

## Build and verify

```bash
make -j4
make check syntax   # Checks that do not require archived data.
make verify         # Full verification; requires the local results archive.
```

The results archive (`results/`) is not part of the repository. Without it,
only `check` and `syntax` run.

Figures and logs need additional Python packages:

```bash
python3 -m venv .venv
source .venv/bin/activate
python -m pip install -r requirements.txt
```

Use `make help` to list all targets.

## Experiments and results

Alice maximizes the payoff and Bob minimizes it. For payoff matrix `A` and
strategies `x` and `y`, the accuracy measure is:

```text
gap(x, y) = max(A*y) - min(A^T*x)
```

The target is `gap <= eps`. All matrices are square.

| Experiment | Measurement | Recorded outcome |
|---|---|---|
| E1 | Gap at the fixed iteration horizon | All 16,800 outcomes across 168 configurations met the target |
| E2 | Queries at that horizon, compared with `2*n*T_delta` | All 88 configurations matched the formula |
| E3 | First iteration `tau` meeting the target, and queries `2*n*tau` | All 10,080 trajectories across 
132 configurations met the target |

7,200 of the E1 outcomes (72 configurations) and all 88 E2 measurements come from an earlier run 
whose per-trial data were not retained: only theiraggregates survive, in `results/e1_preserved.csv` and 
`results/e2_preserved.csv`. All other outcomes have raw per-trial records with seeds and counters.

Input families are `uniform` (entries uniform on `[-1, 1]`), `rademacher`
(entries equally likely `-1` or `1`), and `planted` (a pure saddle point of
value `0.25`).

| Experiment | Dimension `n` | Families | Trials per configuration |
|---|---|---|---|
| E1 | 16, 64, 256, 512, 1024, 2048, 4096 | All three | 100 |
| E2 | Powers of two from 32 to 32768 | Uniform | 1 |
| E3 | Powers of two from 32 to 4096 | All three | 100 |
| E3 | 8192 / 16384 / 32768 | All three | 25 / 10 / 5 |

All experiments use `eps` in `{0.4, 0.3, 0.2, 0.1}` and `eta = eps/4`.
E1 and E2 use `delta` in `{0.1, 0.05}` and horizon:

```text
T_delta = ceil(16 * eps^(-2) * ln(n^2/delta))
```

E3 stops at the first successful iteration, or at the cap of `100*T_0.05`
(never reached).

## Algorithm

Each iteration samples one action per player from the current scores, then
reads one column and one row of `A` to update them. Each iteration therefore
costs `2*n` entry queries.

## Run experiments

The build produces:

- `main` - fixed-horizon E1/E2 runs.
- `augmented`, `augmented_large` - joint E1/E3 or adaptive E3 runs.
- `crosscheck`, `adaptive_checks` - tests.

Examples:

```bash
mkdir -p results/examples
# MODE FAMILY N EPS TRIAL MATRIX_SEED ALGO_SEED DIRECT_CHECK
./augmented joint uniform 512 0.3 0 42 99 1 > results/examples/joint.csv
./augmented adaptive planted 64 0.2 0 42 99 1 > results/examples/adaptive.csv

./main --experiment e1 --family uniform --m 64 --n 64 \
       --eps 0.4,0.3,0.2,0.1 --delta 0.1,0.05 --trials 100 \
       --out results/examples/fixed.csv
```

Run `./main --help` for all options.

Full grids:

```bash
python3 scripts/run_augmented_grid.py --dry-run
python3 scripts/run_fixed_grid.py e1 --dry-run
```

Drop `--dry-run` to actually run them. Full grids take a long time and need
about 4 GiB of memory for the largest matrices.

`scripts/lp_gate.py` optionally checks E1 results against exact linear
programming solutions (needs `requirements-lp.txt`).

## Rebuild analysis and figures

With the results archive:

```bash
make validate   # Check raw trajectories.
make analyze    # Rebuild summary tables.
make figures    # Export the plots to figures/.
make log        # Write the results.txt log.
```

## Source layout

| Path | Contents |
|---|---|
| `src/` | C++ sources (algorithm, experiment driver, matrix storage, validation) |
| `include/` | C++ headers |
| `scripts/` | Runners, validation, analysis, and plotting |
| `figures/` | Final plots (PDF and PNG) |
