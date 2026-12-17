"""Validate the second native producer with size and minimum-name traversal."""

import argparse
import subprocess
from pathlib import Path
from tempfile import TemporaryDirectory

from alternatives_signal import Panel, require, seal, table
from alternatives_signal_native import check_output, receipt
from alternatives_signal_oracle import Fitch, queries, rosters, sources, summary


def arrange(t):
    def rec(v):
        if isinstance(v, str):
            return (1, v, v)
        (n, a, x), (m, b, y) = sorted(map(rec, v))
        return n + m, min(a, b), (x, y)

    return rec(t)[2]


def expected(panel):
    available = [(arrange(t), p) for t, p in sources(panel)]
    scanned, visits = queries(panel, available, "ranked4")
    record = summary(panel, "aligned", scanned, visits)
    parents = list(map(arrange, [panel.w, *panel.raw]))
    charges = Fitch(panel.x, True, True).run(
        parents, {t: (price, moves) for t, price, moves in visits}
    )
    record.update({k: v for k, v in charges.items() if k != "ns"})
    return record


def exercise(panel, exe, path, check):
    path.parent.mkdir(parents=True, exist_ok=True)
    report = path.with_suffix(".stdout")
    exists = path.exists()
    with TemporaryDirectory() as tmp:
        target = Path(tmp) / path.name if exists else path
        require(not check or exists, "missing prior receipt")
        cmd = [
            exe,
            "joint",
            "--alternative-nni",
            panel.snapshot / "source.pb",
            panel.original,
            target,
            "aligned",
            "4",
            "4",
            "4096",
            "788039",
            "500000000",
            "536870912",
            "30000",
        ]
        run = subprocess.run(
            cmd, capture_output=True, check=True, timeout=40, text=True
        )
        record = receipt(run.stdout)
        if exists:
            old = receipt(report.read_text())
            require(target.read_bytes() == path.read_bytes(), "different aligned donor")
            require(
                all(old[k] == v for k, v in record.items() if k != "elapsed_ns"),
                "different charge",
            )
        else:
            report.write_text(run.stdout)
    return record


def run(root, exe, check):
    src = root / "signal"
    files = [Path(__file__).resolve(), exe]
    for label, seed, rows in rosters(root):
        results = []
        for r in rows:
            panel = Panel(r, seed)
            target = {k: str(v) for k, v in expected(panel).items()}
            file = src / ("aligned-" + label) / (panel.case + ".pb")
            record = exercise(panel, exe, file, check)
            results.append(check_output(r, panel.x, record, file, target))
        dst = src / f"aligned-{label}.tsv"
        table(dst, results, check=check or dst.exists())
        files.append(dst)
        print(
            label,
            len(rows),
            *[
                sum(int(r[k]) for r in results)
                for k in ("best", "moves", "novel", "hits", "misses", "sites", "work")
            ],
            flush=True,
        )
    seal(src / "aligned.json", files, check)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("exe", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.archive.resolve(), args.exe.resolve(), args.check)
