"""Which coordinates preserve all action distinctions on a fixed menu?"""

import argparse
import csv
from collections import Counter, defaultdict
from pathlib import Path

import numpy as np
from frontier_actions import digest, read, require, write
from response_audit import minimum
from response_audit_lock import ALL, differences


def measure(codes):
    matrix = np.vstack([differences(g) for g in codes])
    needed = matrix.any(axis=1)
    graft = matrix[:, ::2].any(axis=1)
    free = matrix[:, 1::2].any(axis=1)
    sizes = Counter(len(minimum(differences(g))) for g in codes)
    return {
        "menus": len(codes),
        "distinct": int(needed.sum()),
        "missed_graft_only": int((needed & ~graft).sum()),
        "missed_free_only": int((needed & ~free).sum()),
        "minimum_joint": list(minimum(matrix)),
        "size_counts": {str(k): v for k, v in sorted(sizes.items())},
    }


def assess(root, check):
    older = root.parent / "atg-diverge.J37CS3H5/labels/test_cases.tsv"
    prior = defaultdict(lambda: defaultdict(list))
    with older.open() as stream:
        for x in csv.DictReader(stream, delimiter="\t"):
            for name in ALL:
                prior[x["uid"]][name].append(int(x[name]))
    dest = root / "audit"
    new = root / "schedule/forecast.json"
    extra = dest / "forecast.json"
    locked = read(extra)
    require(
        locked["inputs"]["test_cases.tsv"] == digest(older)
        and locked["inputs"]["forecast.json"] == digest(new),
        "forecast drift",
    )
    doc = {
        "inputs": {
            "historical": digest(older),
            "fresh": digest(new),
            "extra": digest(extra),
        },
        "prior": measure(list(prior.values())),
        "fresh": measure([r["codes"]["response"] for r in read(new)]),
        "triple": measure(list(locked["triple"].values())),
    }
    out = dest / "cover.json"
    if check:
        require(read(out) == doc, "cover changed")
    else:
        require(not out.exists(), "cover exists")
        write(out, doc)
    print(doc)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    assess(args.archive.resolve(), args.check)
