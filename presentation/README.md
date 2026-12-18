# Seminar presentation

Beamer slides for the seminar *Approximate Nash Equilibria in Two-Player
Zero-Sum Matrix Games*.

The presentation covers the game-theoretic background, classical randomized
algorithms, the deterministic query lower bound, the quantum extension,
and the experimental results.

## Contents

- `main.tex` - Main LaTeX source.
- `figures/` - Experimental plots and the university logo.

## Compilation

From this directory, with a LaTeX installation containing the packages
declared in `main.tex`:

```bash
mkdir -p build
pdflatex -halt-on-error -output-directory=build main.tex
pdflatex -halt-on-error -output-directory=build main.tex
```

The presentation is generated as `build/main.pdf`.
A compiled copy is committed as [`main.pdf`](main.pdf).
Compile twice to resolve references and navigation information.
