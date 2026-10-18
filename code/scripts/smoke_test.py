"""Small end-to-end checks; no full experiment sweep and no archived writes."""

import csv
import io
import math
import os
from pathlib import Path
import subprocess
import tempfile

from run_augmented_grid import validate_csv

ROOT = Path(__file__).resolve().parents[1]


def run(command, **kwargs):
    return subprocess.run(
        command,
        cwd=ROOT,
        text=True,
        capture_output=True,
        check=True,
        **kwargs,
    )


def compare_archive(filename):
    archived = list(csv.reader((ROOT / "results/runs" / filename).read_text().splitlines()))
    row = archived[0]
    output = run([str(ROOT / "augmented"), *row[1:8], "1"]).stdout
    measured = list(csv.reader(output.splitlines()))
    if len(archived) != len(measured):
        raise AssertionError("checkpoint count changed")
    for old, new in zip(archived, measured):
        if len(old) != len(new):
            raise AssertionError("CSV shape changed")
        for index, (a, b) in enumerate(zip(old, new)):
            if old[0] == "RUN" and index in (17, 18):
                continue  # Generation and runtime vary between machines.
            try:
                equal = math.isclose(float(a), float(b), rel_tol=1e-12, abs_tol=1e-12)
            except ValueError:
                equal = a == b
            if not equal:
                raise AssertionError((filename, index, a, b))


def main():
    # Archive replay requires the ordinary matrix representation.
    os.environ.pop("AGT_COMPACT_MATRIX", None)
    for family in ("uniform", "rademacher", "planted"):
        compare_archive(f"adaptive_{family}_n32_e0.4_r000.csv")
    compare_archive("joint_uniform_n512_e0.4_r000.csv")
    for compact in (False, True):
        environment = dict(os.environ)
        if compact:
            environment["AGT_COMPACT_MATRIX"] = "1"
        else:
            environment.pop("AGT_COMPACT_MATRIX", None)
        command = [
            str(ROOT / "augmented_large"),
            "adaptive", "planted", "16", "all", "0", "42", "99", "1",
        ]
        output = run(command, env=environment).stdout
        assert sum(row.startswith("RUN,") for row in output.splitlines()) == 4

    with tempfile.TemporaryDirectory(prefix="agt-smoke-") as temporary:
        output = Path(temporary) / "e2.csv"
        run([
            str(ROOT / "main"),
            "--experiment", "e2",
            "--dims", "8,16",
            "--eps", "0.4",
            "--delta", "0.1",
            "--trials", "1",
            "--out", str(output),
        ])
        for row in csv.DictReader(output.open()):
            expected_queries = (int(row["m"]) + int(row["n"])) * int(row["T"])
            assert int(row["algo_queries"]) == expected_queries

    dumped = run([
        str(ROOT / "main"),
        "--experiment", "dump",
        "--family", "planted",
        "--m", "5",
        "--n", "7",
        "--matrix-seed", "42",
    ]).stdout.splitlines()
    assert dumped[0] == "5 7" and len(dumped) == 6
    matrix = [[float(value) for value in line.split()] for line in dumped[1:]]
    assert all(len(row) == 7 for row in matrix)
    assert any(all(value >= 0.25 for value in row) for row in matrix)
    assert any(all(matrix[i][j] <= 0.25 for i in range(5)) for j in range(7))
    for value in ("0", "nan", "1.1"):
        failed = subprocess.run(
            [
                str(ROOT / "augmented"),
                "adaptive", "uniform", "8", value, "0", "42", "99", "0",
            ],
            capture_output=True,
        )
        assert failed.returncode != 0

    with tempfile.TemporaryDirectory(prefix="agt-cli-") as temporary:
        destination = Path(temporary) / "protected.csv"
        destination.write_text("existing data\n")
        invalid = [
            ["--m", "8garbage"], ["--n", "0"], ["--trials", "0"],
            ["--trials", "999999999999999999999"], ["--matrix-seed", "-1"],
            ["--algo-seed", "18446744073709551616"], ["--eps", "nan"],
            ["--eps", "0.4,"], ["--delta", "1"], ["--tolerance", "-1"],
            ["--planted-value", "nan"], ["--checkpoints", "-1"],
            ["--experiment", "unknown"], ["--experiment", "e2"],
            ["--experiment", "e2", "--dims", "8,"],
            ["--experiment", "e2", "--dims", "4294967297"],
        ]
        for arguments in invalid:
            failed = subprocess.run(
                [str(ROOT / "main"), "--experiment", "e1", "--out", str(destination),
                 *arguments], capture_output=True, text=True,
            )
            assert failed.returncode == 1, (arguments, failed.stderr)
            assert destination.read_text() == "existing data\n", arguments
        run([
            str(ROOT / "main"), "--experiment", "e2", "--dims", "4",
            "--rect-dims", "3x5", "--eps", "0.4", "--trials", "1",
            "--out", str(destination),
        ])
        with destination.open() as handle:
            assert [(r["m"], r["n"]) for r in csv.DictReader(handle)] == [
                ("4", "4"), ("3", "5")
            ]

    filename = ROOT / "results/runs/adaptive_uniform_n32_e0.4_r000.csv"
    archived = filename.read_text()
    job = ("adaptive", "uniform", 32, 0.4, 0)
    validate_csv(archived, job)
    rows = list(csv.reader(archived.splitlines()))
    for field, value in ((8, "1"), (10, "1"), (12, "nan"), (15, "0"),
                         (16, "-1"), (17, "inf"), (19, "0")):
        altered = [row.copy() for row in rows]
        altered[0][field] = value
        stream = io.StringIO()
        csv.writer(stream).writerows(altered)
        try:
            validate_csv(stream.getvalue(), job)
        except ValueError:
            pass
        else:
            raise AssertionError(f"corrupt RUN field {field} was accepted")
    try:
        validate_csv("\n".join(archived.splitlines()[:-1]), job)
    except ValueError:
        pass
    else:
        raise AssertionError("truncated trajectory was accepted")

    print(
        "PASS: archived trajectories, joint horizons, four-accuracy driver, "
        "float32 mode, E2 counts, invalid inputs, protected outputs, corrupt CSV rejection"
    )


if __name__ == "__main__":
    main()
