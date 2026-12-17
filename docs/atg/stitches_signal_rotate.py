"""Generate new candidate clades by one simultaneous layer of NNI rotations."""

import argparse
from pathlib import Path

from stitches_signal import sets, table
from stitches_signal_chart import Chart


def rotate(chart):
    before = {k: tuple(v) for k, v in chart.edges.items()}
    for p, splits in before.items():
        for q in splits:
            for a in (q, p ^ q):
                b = p ^ a
                for c in before.get(b, ()):
                    d = b ^ c
                    for y in (c, d):
                        x = chart.note(a, y, -2)
                        chart.note(x, p ^ x, -2)


def run(root, cohorts, label, check):
    g = sets(root, "last")[0]
    chart = Chart(g)
    home = root / "signal/chart" / label
    home.mkdir(exist_ok=True, parents=True)
    for c in cohorts:
        for folder in sorted((root / "signal" / c).glob("*")):
            if (folder / "verified.tsv").is_file():
                chart.add(folder / "trace")
    report = [chart.solve("physical", home / "physical.pb", check)]
    rotate(chart)
    print("rotations", len(chart.edges), len(chart.owner), flush=True)
    report.append(chart.solve("rotate", home / "rotate.pb", check))
    out = home / "summary.tsv"
    table(out, report, check=check or out.exists())


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("cohorts")
    cli.add_argument("label")
    cli.add_argument("--check", action="store_true")
    a = cli.parse_args()
    run(a.archive.resolve(), a.cohorts.split(","), a.label, a.check)
