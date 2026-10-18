"""Reproduce the recorded joint E1/E3 trajectories with the original seed schedule.

Completed CSVs are validated before reuse. New files are published atomically.
The large-input jobs run sequentially; --small-only excludes n >= 8192.
This script does not regenerate unavailable historical E1/E2 measurements.
"""

import argparse
import concurrent.futures
import csv
import hashlib
import io
import math
from pathlib import Path
import subprocess

ROOT = Path(__file__).resolve().parents[1]
FAMILIES = ("uniform", "rademacher", "planted")
ACCURACIES = (0.4, 0.3, 0.2, 0.1)


def grid_jobs(small_only=False, limit=None):
    """Return the recorded job order, shared by the runner and archive analysis."""
    small = [
        ("joint" if n >= 512 else "adaptive", family, n, eps, trial)
        for trial in range(100)
        for n in (32, 64, 128, 256, 512, 1024, 2048, 4096)
        for family in FAMILIES
        for eps in ACCURACIES
    ]
    if limit is not None:
        small = small[:limit]
    large = []
    if not small_only and limit is None:
        large = [
            ("adaptive", family, n, "all", trial)
            for n, trials in ((8192, 25), (16384, 10), (32768, 5))
            for trial in range(trials)
            for family in FAMILIES
        ]
    return small, large


def digest(text):
    """Derive a stable 64-bit seed from the recorded job description."""
    return int.from_bytes(hashlib.sha256(text.encode()).digest()[:8], "little")


def describe(job):
    mode, family, n, eps, trial = job
    large = eps == "all"
    if large:
        name = f"adaptive_{family}_n{n}_all_r{trial:03d}"
        stem = f"agt-20261014-large:{{kind}}:{family}:{n}:{trial}"
    else:
        name = f"{mode}_{family}_n{n}_e{eps}_r{trial:03d}"
        stem = f"agt-20261014:{{kind}}:{mode}:{family}:{n}:{eps}:{trial}"
    matrix_seed = digest(stem.format(kind="matrix"))
    algorithm_seed = digest(stem.format(kind="algorithm"))
    binary = ROOT / ("augmented_large" if large else "augmented")
    command = [
        str(binary),
        mode,
        family,
        str(n),
        str(eps),
        str(trial),
        str(matrix_seed),
        str(algorithm_seed),
        str(int(trial == 0)),
    ]
    return name, command


def validate_csv(text, job):
    """Reject incomplete, mismatched, or numerically invalid cached outputs."""
    mode, family, n, eps, trial = job
    expected = list(ACCURACIES) if eps == "all" else [eps]
    records = []
    record = None
    for row in csv.reader(io.StringIO(text)):
        if not row:
            continue
        if row[0] == "RUN":
            if len(row) != 20:
                raise ValueError("RUN row has the wrong number of fields")
            record = (row, [])
            records.append(record)
        elif row[0] == "POINT" and record is not None and len(row) == 4:
            record[1].append(row)
        else:
            raise ValueError("unexpected or incomplete CSV row")
    if len(records) != len(expected):
        raise ValueError("wrong number of trajectories")
    _, command = describe(job)
    for index, ((row, points), accuracy) in enumerate(zip(records, expected)):
        configuration = (row[1], row[2], int(row[3]), float(row[4]), int(row[5]))
        if configuration != (mode, family, n, accuracy, trial):
            raise ValueError("cached run belongs to a different configuration")

        algorithm_seed = (int(command[7]) + index * 1000000007) % (2**64)
        if int(row[6]) != int(command[6]) or int(row[7]) != algorithm_seed:
            raise ValueError("cached run has different seeds")

        horizon10 = math.ceil(16 * math.log(n * n / 0.1) / accuracy**2)
        horizon05 = math.ceil(16 * math.log(n * n / 0.05) / accuracy**2)
        if (int(row[8]), int(row[9]), int(row[10])) != (
            horizon10, horizon05, 100 * horizon05
        ):
            raise ValueError("invalid fixed horizons or cap")
        for field in (12, 13, 16, 17, 18, 19):
            if not math.isfinite(float(row[field])):
                raise ValueError("non-finite run measurement")
        if any(float(row[field]) < 0 for field in (16, 17, 18)):
            raise ValueError("negative error or timing")
        validation_queries = int(row[15])
        tau, cap = int(row[11]), int(row[10])
        if not points or tau < 0 or tau > cap:
            raise ValueError("missing checkpoints or invalid stopping time")
        times = []
        for point in points:
            t, gap, queries = int(point[1]), float(point[2]), int(point[3])
            if (t <= 0 or t > cap or not math.isfinite(gap)
                    or gap < -1e-9 or gap > 2 + 1e-9 or queries != 2 * n * t):
                raise ValueError("invalid gap checkpoint or query count")
            times.append(t)
        if times != sorted(set(times)):
            raise ValueError("checkpoints must be unique and ordered")
        if tau and (
            int(row[14]) != 2 * n * tau
            or float(row[12]) > accuracy
            or (tau > 1 and float(row[13]) <= accuracy)
            or tau not in times
        ):
            raise ValueError("invalid first crossing")
        if tau:
            gap_at_tau = next(float(point[2]) for point in points if int(point[1]) == tau)
            if gap_at_tau != float(row[12]):
                raise ValueError("first-crossing gap disagrees with checkpoint")
            if tau == 1 and float(row[13]) != -1:
                raise ValueError("first iteration has no preceding gap")
        elif int(row[14]) != 0 or float(row[12]) != -1 or float(row[13]) != -1:
            raise ValueError("invalid censored-run sentinels")
        if any(float(point[2]) <= accuracy for point in points
               if not tau or int(point[1]) < tau):
            raise ValueError("checkpoint contradicts first crossing")
        if not math.isfinite(float(row[16])) or float(row[16]) > 1e-9:
            raise ValueError("direct gap validation failed")
        if mode == "joint" and not {int(row[8]), int(row[9])}.issubset(times):
            raise ValueError("fixed-horizon observation missing")
        if tau == 0:
            expected_end = cap
        elif mode == "adaptive":
            expected_end = tau
        else:
            expected_end = max(tau, int(row[9]))
        if times[-1] != expected_end:
            raise ValueError("trajectory output ended prematurely")
        if float(points[-1][2]) != float(row[19]):
            raise ValueError("final gap disagrees with checkpoint")
        required = {1 << power for power in range(expected_end.bit_length())}
        if not required.issubset(times):
            raise ValueError("geometric checkpoint missing")
        check_times = {expected_end} if not tau else {tau}
        horizons = (horizon10, horizon05) if mode == "joint" else (horizon05,)
        check_times.update(t for t in horizons if t <= expected_end)
        # Checks run at the first crossing, fixed horizons and at the cap.
        if expected_end == cap:
            check_times.add(cap)
        expected_validation = len(check_times) * n * n if trial == 0 else 0
        if validation_queries != expected_validation:
            raise ValueError("invalid direct-validation query count")
        if trial != 0 and float(row[16]) != 0:
            raise ValueError("unchecked trajectory has a direct-validation error")


def run_job(job, output, validate_only=False):
    name, command = describe(job)
    destination = output / f"{name}.csv"
    if destination.exists():
        validate_csv(destination.read_text(), job)
        return name, "cached"
    if validate_only:
        raise FileNotFoundError(f"Missing archived run: {destination}")
    process = subprocess.run(command, capture_output=True, text=True, check=True)
    validate_csv(process.stdout, job)
    temporary = destination.with_suffix(".tmp")
    temporary.write_text(process.stdout)
    temporary.replace(destination)
    return name, "measured"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--workers", type=int, default=7)
    parser.add_argument("--output-dir", type=Path, default=ROOT / "results/runs")
    parser.add_argument("--small-only", action="store_true")
    parser.add_argument("--limit", type=int, help="run only the first N small jobs")
    parser.add_argument(
        "--dry-run", action="store_true", help="list counts without executing"
    )
    parser.add_argument(
        "--validate-only",
        action="store_true",
        help="validate existing CSVs; never run C++",
    )
    args = parser.parse_args()
    if args.workers < 1 or (args.limit is not None and args.limit < 1):
        parser.error("workers and limit must be positive")

    small_jobs, large_jobs = grid_jobs(args.small_only, args.limit)

    print(f"Small jobs: {len(small_jobs)}; large jobs: {len(large_jobs)}", flush=True)
    if args.dry_run:
        return
    args.output_dir.mkdir(parents=True, exist_ok=True)
    with concurrent.futures.ThreadPoolExecutor(max_workers=args.workers) as pool:
        futures = pool.map(
            lambda job: run_job(job, args.output_dir, args.validate_only),
            small_jobs,
        )
        for index, result in enumerate(futures, 1):
            if index % 96 == 0 or index == len(small_jobs):
                print(index, "/", len(small_jobs), result, flush=True)

    # A large job shares its matrix across accuracies. Do not parallelize these
    # jobs by default: input storage, not score vectors, dominates memory use.
    for job in large_jobs:
        print(run_job(job, args.output_dir, args.validate_only), flush=True)


if __name__ == "__main__":
    main()
