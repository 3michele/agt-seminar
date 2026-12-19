# Approximate Nash Equilibria in Two-Player Zero-Sum Matrix Games

Seminar for the *Algorithmic Game Theory* course, MSc in Computer Science,
University of Pisa, AY 2025/2026.

**Read the [report (PDF)](report/main.pdf)** or
**the [slides (PDF)](presentation/main.pdf).**

In a two-player zero-sum matrix game, one player chooses a row and the other
chooses a column. The corresponding matrix entry determines the payoff:
one player's gain is the other's loss. Solving the game means computing a
pair of strategies which constitute a Nash equilibrium.

The seminar studies how to compute approximate solutions efficiently,
with particular attention to how much of the payoff matrix an algorithm
needs to read.

Starting from the basic definitions and the minimax theorem, we develop
the classical randomized algorithm of Grigoriadis–Khachiyan, explaining why
deterministic approximation still faces a worst-case query barrier, introducing 
the quantum approach of van Apeldoorn–Gilyén.

| Result | Entry queries / cost |
|---|---|
| Exact solution (linear programming) | Θ(mn): every entry must be read |
| Grigoriadis–Khachiyan (randomized) | O(ε⁻² (m+n) log(m+n)) entries in expectation |
| Any deterministic algorithm, ε < 1/2 | Ω(mn) entries in the worst case |
| van Apeldoorn–Gilyén (quantum, QCRAM) | Õ(√(m+n) · ε⁻³) |

The experimental evaluation examines the classical algorithm's accuracy,
verifies its query accounting, and measures the savings obtained by stopping
as soon as the computed strategies satisfy the requested accuracy.

## Repository contents

- **[report](report)** - Written report for the seminar, with detailed proofs and 
  explanations.
- **[presentation](presentation)** - Slides for the seminar.
- **[code](code)** - Classical implementations (C++23), experiment scripts
  (Python), and generated figures.
- **[papers](papers)** - Reference papers underlying the seminar:
  - `gk1995.pdf` - M. D. Grigoriadis and L. G. Khachiyan, *A sublinear-time
    randomized approximation algorithm for matrix games*, Operations Research
    Letters 18(2):53–58, 1995.
  - `vag2019.pdf` - J. van Apeldoorn and A. Gilyén, *Quantum algorithms for
    zero-sum games*, arXiv:1904.03180, 2019.

## Quick start

```bash
cd code
make -j4             # Build the five C++ programs (no external libraries).
make check syntax    # Numerical checks; no measurement data needed.
```

The raw measurements (`code/results/`) are not part of the repository.
Targets that replay or analyze them (`make smoke`, `make verify`,
`make analyze`, `make figures`, `make log`) need that archive locally.
See [code/README.md](code/README.md) for details.

## License

The code, report and slides are released under the [MIT License](LICENSE).

