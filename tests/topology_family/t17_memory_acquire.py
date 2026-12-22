"""Separate UPGMA panel for the archival retention follow-up."""

from argparse import ArgumentParser
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path

from campaign import table
from t17_founder_acquire import acquire


def main(root, out, jobs):
    out.mkdir(exist_ok=True, parents=True)
    records, costs = [], []
    with ProcessPoolExecutor(max_workers=jobs) as pool:
        for hist, meter in pool.map(acquire, ((root, out, seed, "de-novo") for seed in range(33201, 33219))):
            records.extend(hist)
            costs.append(meter)
    heading = "lineage phase step path work sha256 score key clades"
    table(out/"parent-history.tsv", heading, records)
    prefix = out/"prefix"
    prefix.mkdir(exist_ok=True)
    table(prefix/"parent-history.tsv", heading, (r for r in records if r[1] == "tbr" and int(r[2]) <= 16))
    table(out/"acquisition.tsv", "lineage entry direct terminal work audit scans tbr_work two_ended", costs)


if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    cli.add_argument("root", type=Path)
    cli.add_argument("out", type=Path)
    cli.add_argument("--jobs", type=int, default=2)
    a = cli.parse_args()
    main(a.root, a.out, a.jobs)
