"""Bind T18 archive bytes, policies, prices, observations and protocol."""
import argparse
from pathlib import Path

from a15_founder import check, table
from a15_temporal import rows
from t17_retention import digest
from t18_policy import nominate, read_group
from t18_walk import Alignment, PANELS


def lock(out, verify=True):
    here = Path(__file__).parent
    files = [here/name for name in ("t18_protocol.txt", "t18_walk.py", "t18_policy.py", "t18_lock.py",
                                    "t17_memory.py", "t17_retention.py", "a15_founder.py")]
    files += [out/name for name in ("inputs.tsv", "prefix.tsv", "bids.tsv", "choices.tsv")]
    checks = [(f.name, digest(f)) for f in files]
    if verify:
        check([(r["file"], r["sha256"]) for r in rows(out/"lock.tsv")] == checks, "changed T18 lock")
    else:
        check(not (out/"lock.tsv").exists(), "already sealed")
        table(out/"lock.tsv", "file sha256", checks)


def freeze(root, out):
    check(not (out/"lock.tsv").exists(), "already sealed")
    prefix = rows(out/"prefix.tsv")
    bids, plans = [], []
    for panel in PANELS:
        e = Alignment(root, panel)
        for group in range(6):
            frames = read_group(e, [r for r in prefix if r["panel"] == panel and int(r["group"]) == group])
            audit = []
            for entry in nominate(e, frames, f"{panel}-{group}", audit):
                plans.append([panel, group, *entry])
            bids.extend([panel, group, *r] for r in audit)
        print(panel, len(plans), len(bids), flush=True)
    table(out/"bids.tsv", "panel group packet step size anchor base trees price count joins exteriors", bids)
    table(out/"choices.tsv", "panel group arm k bytes available live possible proposed work "
          "now now_count now_joins payload", plans)
    lock(out, False)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("source", type=Path)
    cli.add_argument("out", type=Path)
    args = cli.parse_args()
    freeze(args.source, args.out)
