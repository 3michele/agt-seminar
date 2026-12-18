# Seminar report

The report develops the mathematical background, the classical
Grigoriadis-Khachiyan algorithm, the deterministic query lower bound,
and the quantum approach of van Apeldoorn-Gilyén. It also describes
the classical experiments and discusses their results.

## Contents

- `main.tex` - Main LaTeX source.
- `figures/` - Figures and other assets used by the report.

## Compilation

From this directory, with a LaTeX installation containing the packages
declared in `main.tex`:

```bash
mkdir -p build
pdflatex -halt-on-error -output-directory=build main.tex
pdflatex -halt-on-error -output-directory=build main.tex
```

The report is generated as `build/main.pdf`.
A compiled copy is committed as [`main.pdf`](main.pdf).
Compile twice to resolve cross-references and the table of contents.
