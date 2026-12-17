"""Estimate charged comparisons on a fixed strict-improvement threshold."""

from argparse import ArgumentParser
from pathlib import Path
from subprocess import run

from repairs_signal import CASES, SPECIAL, forest, read_rows, require, serialize, table


def run_cases(root, check):
    rows = []
    for c in SPECIAL + CASES:
        g = forest(root, c, True)
        cmd = [root / "signal/slots"]
        summary = run(
            cmd,
            text=True,
            input=serialize(g, [g.witness], 1, 788039),
            capture_output=True,
            check=True,
        )
        x = list(map(int, summary.stdout.split()))
        expected = int(read_rows(root / "signal/audit" / c / "passes.tsv")[0]["tested"])
        require(
            len(x) == 12 and x[:4] == [expected] * 4 and x[7] == x[11] == expected,
            "all",
        )
        rows.append(
            {
                "case": c,
                "all": expected,
                "s2": x[4],
                "s4": x[5],
                "s32": x[6],
                "a2": x[8],
                "a4": x[9],
                "a32": x[10],
            }
        )
        print(c, x, flush=True)
    path = root / "signal/slots.tsv"
    table(path, rows, check=check or path.exists())


if __name__ == "__main__":
    cli = ArgumentParser()
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    a = cli.parse_args()
    run_cases(a.archive.resolve(), a.check)
