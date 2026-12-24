"""Optional T28 native regeneration of founders, donors, charts and export controls."""

from argparse import ArgumentParser
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path
from tempfile import TemporaryDirectory

from a15_founder import Experiment, check, table
from a15_founder_native import digest, inspect, optimize, read
from t16_founder_starts import average_linkage
from t26_acquire import GROUPS, TOOL, BINARY
from t26_replay import normalize, replay


def worker(args):
    tool, out, root, g = args
    # Rebuild direct inputs from the original observations, including the
    # UPGMA tie seed. Compare source bytes, winner bytes and audited work.
    base = out/f"prefix-{g}"
    e = Experiment(root)
    e.memo = {}
    with TemporaryDirectory() as work:
        for r in read(base/"direct.tsv"):
            name = r["seed"]
            entry = average_linkage(e, int(name))
            first = Path(work)/(name+".pb")
            e.export(entry, first)
            check(digest(first) == digest(base/"parents"/name/"initial.pb"), "UPGMA drift")
            target = Path(work)/name
            stats, _ = inspect(e, optimize(e, tool, first, target), name, target)
            check(stats[-4]+stats[-3] == int(r["work"]) and
                  digest(target/"witness.pb") == r["sha256"], "direct replay drift")
    jobs = replay((tool, out, g))
    return jobs, normalize((root, out, g))


def run(tool, out, root, dest, workers):
    check(1 <= workers <= 2 and digest(tool) == digest(root/BINARY) == TOOL, "tool or worker limit")
    with ProcessPoolExecutor(max_workers=workers) as pool:
        result = list(pool.map(worker, [(tool,out,root,g) for g in range(GROUPS)]))
    rows = [r for _, group in result for r in group]
    check(len(rows) == GROUPS*8, "missing re-export")
    table(dest, "seed origin native literal same profile_delta tbr_delta key", rows)
    print("verified 40 founders and batches, charts, donors", *(sum(x) for x in
          zip(*(counts for counts,_ in result), strict=True)))
    print("identical normalized keys", sum(r[4] for r in rows), "of", len(rows), flush=True)


if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    for name in ("tool","out","root","dest"):
        cli.add_argument(name, type=Path)
    cli.add_argument("--workers", type=int, default=2)
    a = cli.parse_args()
    run(a.tool.resolve(), a.out.resolve(), a.root.resolve(), a.dest.resolve(), a.workers)
