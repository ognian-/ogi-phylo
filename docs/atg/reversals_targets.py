"""Cross-index surviving d10 cost changes and tabulate joint savings by layer."""

import argparse
import json
from pathlib import Path

import numpy as np
from construct_records import require, sha
from reversals_dual_transfer import cohort
from stitches_rights import save


def targets(root, check):
    branch = root / "branch"

    def read(name):
        return json.loads((branch / (name + ".json")).read_bytes())

    recheck = read("recheck")
    full = read("full")
    anchor = np.loadtxt(
        root.parent / "atg-repairs.F9LZ0XcE/signal/site629.txt", dtype=int
    )
    require(anchor.sum() == 254 and anchor.shape == (667,), "anchor")
    prior = dict(zip(map(tuple, cohort(branch, "full")), full["d4"], strict=True))
    e4 = read("expand")
    survivors = []
    matches = []
    for index, changes in zip(e4["E4"], e4["unresolved"], strict=True):
        x = anchor.copy()
        np.add.at(x, changes[:4], 1)
        np.add.at(x, changes[4:], -1)
        key = prior[tuple(x)]
        require(key in full["offline_survivors"], "missing from physical screen")
        survivors.append(x)
        matches.append(
            {
                "issued_index": index,
                "previous_index": key,
                "increases": ",".join(str(i + 1) for i in changes[:4]),
                "decreases": ",".join(str(i + 1) for i in changes[4:]),
            }
        )
    require(len(set(map(tuple, survivors))) == len(matches) == 14, "E4")
    save(root / "release/targets.tsv", matches, check)

    for name, digest in recheck["files"].items():
        require(sha((branch / name).read_bytes()) == digest, "transfer order")
    first = read("walk")["seeds"]
    ids = np.asarray([i for i in recheck["linear_ids"] if i >= first])
    x = cohort(branch, "remaining").astype(int)
    require(np.array_equal(x, cohort(branch, "walk")[ids - first]), "transfer map")
    hidden = ~np.isin(ids, recheck["offline_ids"])
    path = np.zeros(len(x), bool)
    hits = json.loads((root / "dual/remaining.json").read_bytes())
    require(all(0 <= int(k) < len(x) for k in hits), "path IDs")
    path[list(map(int, hits))] = True
    require(
        (len(ids), hidden.sum(), path.sum(), (path & hidden).sum())
        == (3576, 70, 1184, 13),
        "sample",
    )
    counts = []
    for sample, vectors in (
        ("exhaustive E4 residual", np.stack(survivors)),
        ("sample linear", x),
        ("sample residual", x[~(path | hidden)]),
    ):
        d = vectors - anchor
        require(np.all(d.sum(axis=1) == -1), "different score")
        distance = d.clip(min=0).sum(axis=1)
        for e in sorted(set(distance)):
            a, b = d[distance == e][:, [542, 611]].T < 0
            counts.append(
                {
                    "sample": sample,
                    "E": int(e),
                    "total": len(a),
                    "both": int((a & b).sum()),
                    "only543": int((a & ~b).sum()),
                    "only612": int((~a & b).sum()),
                    "neither": int((~a & ~b).sum()),
                }
            )
    save(root / "release/motifs.tsv", counts, check)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("study", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    targets(args.study.resolve(), args.check)
