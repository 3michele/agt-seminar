# Experiment guide

The [main README](README.md) contains the experiment definitions, parameters,
build instructions, and commands for running experiments and rebuilding analysis.

To build the programs and verify the archived data, run from `code/`
with the complete results archive available locally:

```bash
make -j4 all
make verify
```

Run `make log` to generate the complete annotated measurement log as
`results.txt`. Log generation requires the packages in `requirements.txt`.
