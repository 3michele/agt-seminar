"""Rebuild summary CSVs from the archived trajectories and preserved aggregates.

E1 has two observation times per joint trajectory; E3 has one first crossing.
Historical trial-level data are unavailable and are never synthesized.
"""

import collections
import csv
import json
import math
from pathlib import Path
import statistics

from run_augmented_grid import describe, grid_jobs, validate_csv

ROOT = Path(__file__).resolve().parents[1]
RESULTS_DIR = ROOT / 'results'


def read_runs():
    """Read each RUN record together with its following POINT records."""
    small, large = grid_jobs()
    jobs = {describe(job)[0] + '.csv': job for job in small + large}
    files = sorted((RESULTS_DIR / 'runs').glob('*.csv'))
    actual = {path.name for path in files}
    if actual != set(jobs):
        raise ValueError(
            f'Archive file set mismatch: {len(set(jobs) - actual)} missing, '
            f'{len(actual - set(jobs))} unexpected CSVs'
        )
    runs = []
    for path in files:
        text = path.read_text()
        try:
            validate_csv(text, jobs[path.name])
        except (ValueError, IndexError) as error:
            raise ValueError(f'{path.name}: {error}') from error
        run = None
        for record in csv.reader(text.splitlines()):
            if not record:
                continue
            if record[0] == 'RUN':
                run = dict(
                    mode=record[1],
                    family=record[2],
                    n=int(record[3]),
                    eps=float(record[4]),
                    trial=int(record[5]),
                    matrix_seed=int(record[6]),
                    algorithm_seed=int(record[7]),
                    T_delta10=int(record[8]),
                    T_delta05=int(record[9]),
                    cap=int(record[10]),
                    tau=int(record[11]),
                    gap_tau=float(record[12]),
                    gap_before_tau=float(record[13]),
                    queries_tau=int(record[14]),
                    validation_queries=int(record[15]),
                    direct_gap_error=float(record[16]),
                    generation_seconds=float(record[17]),
                    algorithm_validation_seconds=float(record[18]),
                    gap_end=float(record[19]),
                    points=[],
                    source=path.name,
                )
                runs.append(run)
            elif record[0] == 'POINT':
                run['points'].append(dict(
                    t=int(record[1]),
                    gap=float(record[2]),
                    queries=int(record[3]),
                ))
    return sorted(
        runs,
        key=lambda run: (run['n'], run['family'], run['eps'], run['trial']),
    )


def wilson(successes, trial_count):
    """Return the 95% Wilson interval for the observed success rate."""
    z = 1.959963984540054
    proportion = successes / trial_count
    denominator = 1 + z * z / trial_count
    center = (proportion + z * z / (2 * trial_count)) / denominator
    spread = z * math.sqrt(
        proportion * (1 - proportion) / trial_count
        + z * z / (4 * trial_count * trial_count)
    ) / denominator
    return center - spread, center + spread


def write_csv(path, rows):
    if not rows:
        return
    with path.open('w') as handle:
        writer = csv.DictWriter(handle, fieldnames=list(rows[0]))
        writer.writeheader()
        writer.writerows(rows)


def sample_stdev(values):
    """Use one float rounding of variance across supported Python versions.

    statistics.stdev changed its square-root rounding in Python 3.11, which
    otherwise introduces last-bit CSV differences between 3.10 and newer runs.
    """
    return math.sqrt(statistics.variance(values)) if len(values) > 1 else 0


def main():
    runs = read_runs()
    e1 = collections.defaultdict(list)
    e3 = collections.defaultdict(list)
    e1_trials = []
    e3_trials = []
    trajectories = []

    for run in runs:
        key = (run['family'], run['n'], run['eps'])
        e3[key].append(run)
        assert len({point['t'] for point in run['points']}) == len(run['points'])
        for point in run['points']:
            assert point['queries'] == 2 * run['n'] * point['t']
            trajectories.append(dict(
                family=run['family'],
                n=run['n'],
                eps=run['eps'],
                trial=run['trial'],
                **point,
            ))
        if run['tau']:
            assert run['gap_tau'] <= run['eps']
            assert run['queries_tau'] == 2 * run['n'] * run['tau']
            assert run['tau'] == 1 or run['gap_before_tau'] > run['eps']
        assert run['direct_gap_error'] < 1e-09
        e3_trials.append({
            field: value
            for field, value in run.items()
            if field != 'points'
        })
        if run['mode'] == 'joint':
            for delta, field in [(0.1, 'T_delta10'), (0.05, 'T_delta05')]:
                points = [point for point in run['points'] if point['t'] == run[field]]
                assert len(points) == 1
                gap = points[0]['gap']
                row = dict(
                    family=run['family'],
                    n=run['n'],
                    eps=run['eps'],
                    delta=delta,
                    trial=run['trial'],
                    matrix_seed=run['matrix_seed'],
                    algorithm_seed=run['algorithm_seed'],
                    T=run[field],
                    gap=gap,
                    success=int(gap <= run['eps']),
                    queries=points[0]['queries'],
                )
                e1_trials.append(row)
                e1[key + (delta,)].append(row)

    # Historical summaries have no individual gaps or sample deviations.
    summaries = []
    for record in csv.DictReader((RESULTS_DIR / 'e1_preserved.csv').open()):
        summaries.append(dict(
            family=record['family'],
            n=int(record['n']),
            eps=float(record['eps']),
            delta=float(record['delta']),
            trials=int(record['trials']),
            successes=int(record['successes']),
            mean_gap=float(record['mean_gap']),
            sd_gap='',
            min_gap='',
            max_gap='',
            wilson_low=wilson(int(record['successes']), int(record['trials']))[0],
            wilson_high=1.0,
            provenance=record['provenance'],
        ))
    for (family, dimension, accuracy, delta), group in sorted(e1.items()):
        gaps = [run['gap'] for run in group]
        successes = sum(run['success'] for run in group)
        lower, upper = wilson(successes, len(group))
        summaries.append(dict(
            family=family,
            n=dimension,
            eps=accuracy,
            delta=delta,
            trials=len(group),
            successes=successes,
            mean_gap=statistics.mean(gaps),
            sd_gap=sample_stdev(gaps),
            min_gap=min(gaps),
            max_gap=max(gaps),
            wilson_low=lower,
            wilson_high=upper,
            provenance='recorded trajectories',
        ))

    # Exclude censored runs from the stopping-time statistics.
    adaptive_summaries = []
    for (family, dimension, accuracy), group in sorted(e3.items()):
        assert len({run['trial'] for run in group}) == len(group)
        taus = [run['tau'] for run in group if run['tau']]
        trial_count = len(group)
        converged_count = len(taus)
        mean = statistics.mean(taus) if converged_count else math.nan
        sd = sample_stdev(taus)
        adaptive_summaries.append(dict(
            family=family,
            n=dimension,
            eps=accuracy,
            trials=trial_count,
            converged=converged_count,
            censored=trial_count - converged_count,
            mean_tau=mean,
            sd_tau=sd,
            min_tau=min(taus) if converged_count else '',
            max_tau=max(taus) if converged_count else '',
            mean_queries=2 * dimension * mean,
            mean_ratio=2 * mean / dimension,
            min_ratio=2 * min(taus) / dimension if converged_count else '',
            max_ratio=2 * max(taus) / dimension if converged_count else '',
            below_full_scan=sum(2 * t < dimension for t in taus),
            T_delta05=group[0]['T_delta05'],
            fixed_to_adaptive=group[0]['T_delta05'] / mean if converged_count else '',
            max_direct_gap_error=max(run['direct_gap_error'] for run in group),
        ))

    write_csv(RESULTS_DIR / 'e1_summary.csv', summaries)
    write_csv(RESULTS_DIR / 'e1_trials.csv', e1_trials)
    write_csv(RESULTS_DIR / 'e3_summary.csv', adaptive_summaries)
    write_csv(RESULTS_DIR / 'e3_trials.csv', e3_trials)
    write_csv(RESULTS_DIR / 'trajectories.csv', trajectories)
    metadata = dict(
        e1_configurations=len(summaries),
        e1_outcomes=sum(run['trials'] for run in summaries),
        e1_successes=sum(run['successes'] for run in summaries),
        e3_configurations=len(adaptive_summaries),
        e3_runs=sum(run['trials'] for run in adaptive_summaries),
        e3_censored=sum(run['censored'] for run in adaptive_summaries),
        new_recorded_trajectories=len(runs),
        max_direct_gap_error=max(run['direct_gap_error'] for run in runs),
    )
    (RESULTS_DIR / 'summary.json').write_text(json.dumps(metadata, indent=2) + '\n')
    print(json.dumps(metadata, indent=2))


if __name__ == '__main__':
    main()
