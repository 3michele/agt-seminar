# Seminar presentation

Slides for the seminar presentation.

## Contents

- `main.tex` - Main LaTeX source.
- `figures/` - Experimental plots.

## Compilation

From this directory:

```bash
mkdir -p build
pdflatex -halt-on-error -output-directory=build main.tex
pdflatex -halt-on-error -output-directory=build main.tex
```

The presentation is generated as `build/main.pdf`.
