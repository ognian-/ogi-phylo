"""Generate all fresh T18 paths and expose only direct named addresses."""

from argparse import ArgumentParser
from concurrent.futures import ProcessPoolExecutor
from contextlib import redirect_stdout
from io import StringIO
from pathlib import Path

from a15_founder import check, table
from a15_founder_native import digest
from t17_founder_acquire import acquire

PIN = "7fa6bcd465621cad8c2f221610fdb605cd2db23cce8ebff8a3ac68e1a80563f7"


def trial(args):
    with redirect_stdout(StringIO()):
        return acquire(args)


def run(root, out, jobs):
    check(1 <= jobs <= 2, "one or two simultaneous acquisitions")
    out.mkdir(exist_ok=True, parents=True)
    spec = out / "seeds.txt"
    if not spec.exists():
        spec.write_bytes(Path(__file__).with_name("t18_founder_seeds.txt").read_bytes())
    check(digest(spec) == PIN and not (out / "sealed.sha256").exists(), "seed assignment or stale output")
    batches = [(root, out, i, "de-novo") for i in range(34101, 34131)]
    batches += [(root, out, i) for i in range(34131, 34143)]
    cases, history, stats = [], [], []
    with ProcessPoolExecutor(max_workers=jobs) as pool:
        for path, meter in pool.map(trial, batches):
            origin, = (r for r in path if r[1] == "direct")
            cases.append([origin[0], origin[7], origin[8]])
            history.extend(path)
            stats.append(meter)
            print("acquired", origin[0], flush=True)
    table(out / "parent-history.tsv", "lineage phase step path work sha256 score key clades", history)
    table(out / "acquisition.tsv", "lineage entry direct terminal work audit scans tbr_work two_ended", stats)
    table(out / "direct.tsv", "lineage key clades", cases)


if __name__ == "__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("root", type=Path)
    p.add_argument("out", type=Path)
    p.add_argument("--jobs", type=int, default=2)
    a = p.parse_args()
    run(a.root, a.out, a.jobs)
