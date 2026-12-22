"""Acquire the T20 horizon using frozen T17 single-founder and TBR tools."""
import argparse
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path

from a15_founder import table, check
from a15_founder_native import digest
from t18_founder_acquire import trial


def run(root, out, jobs):
    check(jobs in (1, 2), "acquisition workers")
    out.mkdir(exist_ok=True, parents=True)
    spec = out / "protocol.txt"
    check(not spec.exists(), "use a fresh directory")
    spec.write_bytes(Path(__file__).with_name("t20_protocol.txt").read_bytes())
    print(digest(spec), flush=True)
    histories, stats, direct = [], [], []
    batches = [(root, out, i, "de-novo") for i in range(37101, 37125)]
    with ProcessPoolExecutor(max_workers=jobs) as pool:
        for i, (path, meter) in enumerate(pool.map(trial, batches)):
            origin, = (r for r in path if r[1] == "direct")
            direct.append([origin[0], origin[7], origin[8]])
            histories.extend(path)
            stats.append(meter)
            print("acquired", i+1, flush=True)
    table(out / "parent-history.tsv", "lineage phase step path work sha256 score key clades", histories)
    table(out / "direct.tsv", "lineage key clades", direct)
    table(out / "acquisition.tsv", "lineage entry direct terminal work audit scans tbr_work two_ended", stats)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("root", type=Path)
    cli.add_argument("out", type=Path)
    cli.add_argument("--jobs", type=int, default=1)
    args = cli.parse_args()
    run(args.root, args.out, args.jobs)
