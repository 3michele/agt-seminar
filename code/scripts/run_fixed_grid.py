"""Execute fresh E1/E2 runs using the fixed-horizon C++ driver.

The default writes to results/fresh_fixed and never overwrites archived summaries.
Full E2 runs really execute all T rounds; --dry-run only lists commands.
"""

import argparse
from pathlib import Path
import subprocess

ROOT = Path(__file__).resolve().parents[1]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("experiment", choices=("e1", "e2"))
    parser.add_argument("--output-dir", type=Path, default=ROOT / "results/fresh_fixed")
    parser.add_argument(
        "--smoke",
        action="store_true",
        help="n=16, eps=0.4, delta=0.1, one trial",
    )
    parser.add_argument("--dry-run", action="store_true")
    args = parser.parse_args()

    eps = "0.4" if args.smoke else "0.4,0.3,0.2,0.1"
    delta = "0.1" if args.smoke else "0.1,0.05"
    if not args.dry_run:
        args.output_dir.mkdir(parents=True, exist_ok=True)

    jobs = []
    if args.experiment == "e1":
        for n in ([16] if args.smoke else [16, 64, 256, 512, 1024, 2048, 4096]):
            for family in ("uniform", "rademacher", "planted"):
                settings = ["--family", family, "--m", str(n), "--n", str(n)]
                jobs.append((f"e1_{family}_n{n}.csv", settings))
    else:
        dimensions = "16" if args.smoke else ",".join(str(2**power) for power in range(5, 16))
        jobs.append(("e2.csv", ["--family", "uniform", "--dims", dimensions]))

    for filename, settings in jobs:
        trials = 1 if args.smoke or args.experiment == "e2" else 100
        command = [
            str(ROOT / "main"),
            "--experiment", args.experiment,
            *settings,
            "--eps", eps,
            "--delta", delta,
            "--trials", str(trials),
            "--out", str(args.output_dir / filename),
        ]
        print(" ".join(command), flush=True)
        if not args.dry_run:
            if (args.output_dir / filename).exists():
                raise FileExistsError(f"Refusing to overwrite {args.output_dir / filename}")
            subprocess.run(command, check=True)


if __name__ == "__main__":
    main()
