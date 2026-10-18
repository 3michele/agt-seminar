# Approximate Nash Equilibria in Two-Player Zero-Sum Matrix Games

In a two-player zero-sum matrix game, one player chooses a row and the other
chooses a column. The corresponding matrix entry determines the payoff:
one player's gain is the other's loss. Solving the game means computing a 
pair of strategies which constitute a Nash equilibrium.

The seminar studies how to compute approximate solutions efficiently,
with particular attention to how much of the payoff matrix an algorithm
needs to read.

Starting from the basic definitions and the minimax theorem, it develops
the classical randomized algorithm of Grigoriadis–Khachiyan, explains why
deterministic approximation still faces a worst-case query barrier, and
introduces the quantum approach of van Apeldoorn-Gilyén.

The experimental evaluation examines the classical algorithm's accuracy,
verifies its query accounting, and measures the savings obtained by stopping
as soon as the computed strategies satisfy the requested accuracy.

## Repository contents

- **[report/](report/)** - The written report, including background, both for
  the classical and quantum concepts, algorithm descriptions, theoretical 
  analysis, and experimental results.
- **[presentation/](presentation/)** - The slides for the seminar, presenting 
  the main ideas, guarantees, and findings.
- **[code/](code/)** - Classical implementations, experiment scripts,
  and generated figures. 
- **[papers/](papers/)** - The reference papers underlying the seminar.

