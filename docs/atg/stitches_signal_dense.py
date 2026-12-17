"""Reprice the pooled named chart with a streaming bit-plane DP."""

from argparse import ArgumentParser
from io import StringIO
from pathlib import Path
from subprocess import run

from cursors_signal_attach import colours
from cursors_signal_native import encode
from stitches_signal import require, sets, table
from stitches_signal_chart import Chart
from stitches_signal_check import exported
from stitches_signal_rotate import rotate


def solve(root, name, cohorts, check):
    g = sets(root, "last")[0]
    chart = Chart(g)
    home = root / "signal/chart" / name
    home.mkdir(exist_ok=True, parents=True)
    for c in cohorts:
        for folder in sorted((root / "signal" / c).glob("*")):
            if (folder / "verified.tsv").is_file():
                chart.add(folder / "trace")
    results = []
    for mode in ("physical", "rotation"):
        if mode == "rotation":
            rotate(chart)
        out = home / f"{mode}.txt"
        lines = sorted(chart.edges, key=lambda p: (p.bit_count(), p))
        keys = {c: i for i, c in enumerate(chart.tips)}
        with StringIO() as stream:
            print(g.n, len(g.active), len(lines), file=stream)
            print(colours(g, g.ref), file=stream)
            for i in range(g.n):
                print(colours(g, g.msg(i)), file=stream)
            for cl in lines:
                keys[cl] = len(keys)
                v = [str(len(chart.edges[cl]))]
                for a in sorted(chart.edges[cl]):
                    v.extend((str(keys[a]), str(keys[cl ^ a])))
                print(" ".join(v), file=stream)
            if check or out.exists():
                require(out.read_text() == stream.getvalue(), "changed clade input")
            else:
                out.write_text(stream.getvalue())
        print(mode, len(lines), len(chart.owner), flush=True)
        with out.open() as inp:
            issued = run(
                [root / "signal/dense"], stdin=inp, stdout=-1, text=True, check=True
            )
        report, tree = issued.stdout.splitlines()
        t = exported(g, list(map(int, tree.split())))
        row = dict(
            zip(
                [
                    "best",
                    "clades",
                    "splits",
                    "joins",
                    "generated",
                    "comparisons",
                    "peak",
                ],
                map(int, report.split()),
                strict=True,
            )
        )
        require(
            g.score(t) == row["best"]
            and len(chart.owner) == row["splits"]
            and row["clades"] == len(lines),
            "reprice",
        )
        usage = {}
        for n in g.nodes(t):
            if n >= g.n:
                l, r = g.children[n]
                first = chart.owner[g.tax[n], min(g.tax[l], g.tax[r])]
                usage[first] = usage.get(first, 0) + 1
        dest = home / (mode + ".pb")
        cost, ua = encode(g, t, dest, check or dest.exists())
        require(cost == row["best"], "witness")
        print(mode, row, "rotated", usage.get(-2, 0), flush=True)
        if cost < 629:
            print("RECORD", dest, cost, flush=True)
        results.append({"method": mode, **row, "rotated": usage.get(-2, 0), "ua": ua})
    dest = home / "summary.tsv"
    table(dest, results, check=check or dest.exists())


if __name__ == "__main__":
    cli = ArgumentParser()
    cli.add_argument("archive", type=Path)
    cli.add_argument("name")
    cli.add_argument("cohorts")
    cli.add_argument("--check", action="store_true")
    a = cli.parse_args()
    solve(a.archive.resolve(), a.name, a.cohorts.split(","), a.check)
