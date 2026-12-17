"""Reconcile complementary rejection ledgers by exact historical vector index."""

import argparse
from collections import Counter
from pathlib import Path

import numpy as np
from construct_records import require, sha
from horizons_branch_mask import weights
from horizons_branch_price import matrix
from horizons_branch_roster import domain
from stitches_branch import read
from stitches_rights import save


def reconcile(h):
    old = h.parent / "atg-reversals.kWiz1OWq/branch"
    b = h / "branch"
    s = h / "signal"
    primary = read(b / "final.info")
    claims = [b / (f + ".json") for f in ("masked", "repriced", "marked")] + [
        h / "paths/bonus.json",
        h / "paths/bonus5.json",
    ]
    require([sha(p.read_bytes()) for p in claims] == primary["digests"], "wrong rows")
    A, B = matrix([r for p in claims for r in read(p)])
    X = domain(old)[:, :667]
    require(
        len(B) == 92 and X.shape == (3576, 667) and np.all(X.sum(axis=1) == 253),
        "domain",
    )
    hits = A @ X.T < B[:, None]
    rules = sorted(set(weights(old / "issued/proof.txt").values()))
    unpaid = np.zeros(len(X), dtype=bool)
    for k, debit in rules:
        unpaid |= X[:, k].sum(axis=1) < debit
    require(np.flatnonzero(unpaid).tolist() == primary["higher"]["unpaid"], "premises")
    reasons = {}
    for i in range(len(X)):
        if hits[:, i].any():
            reasons[i] = "path"
        elif unpaid[i]:
            reasons[i] = "operand"

    def left():
        return sorted(set(range(len(X))) - reasons.keys())

    require(left() == primary["higher"]["left"], "row mismatch")
    for kind, file in [
        ("growth", h / "growth/all.json"),
        ("late_other", b / "extra.json"),
        ("e5", b / "extra5.json"),
    ]:
        result = read(file)
        require(result["unpaid"] == primary["higher"]["unpaid"], "changed domain")
        for group in result["hits"]:
            for key in group:
                require(0 <= int(key) < len(X), "sample ID")
                reasons.setdefault(int(key), kind)
        if kind == "growth":
            require(left() == primary["higher"]["after_growth"], "growth mismatch")
    nearest = read(b / "nearest5.json")
    require(left() == nearest["broad"], "misaligned transfer")
    gate = np.loadtxt(s / "all.gate", dtype=int)
    tail = read(b / "tail.json")
    require(
        tail["broad"] == [i for i in left() if not gate[i, 0]]
        and tail["gate"] == sha((s / "all.gate").read_bytes())
        and tail["verified_rows"] == 1218607,
        "tail",
    )
    audit = read(s / "full.json")
    local = read(s / "deferred.json")
    for record in (audit, local):
        require(
            record["gate"] == tail["gate"]
            and record["nearest5"] == sha((b / "nearest5.json").read_bytes()),
            "structural inputs",
        )
    all_rules = audit["outcomes"]
    require(
        set(map(int, all_rules)) == set(range(len(X)))
        and sorted(map(int, local["outcomes"])) == left(),
        "structural domain",
    )
    rejects = {"single", "count", "cut", "fan", "laminar"}
    for i in left():
        rule = local["outcomes"][str(i)]
        require(rule == all_rules[str(i)] and rule in rejects, "unresolved position")
        reasons[i] = rule
    require(not left(), "coverage")
    return [
        {
            "index": i,
            "vector_sha256": sha(np.asarray(x, dtype="<i8").tobytes()),
            "first": reasons[i],
            "structural": all_rules[str(i)],
            "path": int(hits[:, i].argmax()) if hits[:, i].any() else "",
        }
        for i, x in enumerate(X)
    ]


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    rows = reconcile(args.archive.resolve())
    save(args.archive / "release/coverage.tsv", rows, args.check)
    print(
        "sample positions",
        len(rows),
        "distinct cost vectors",
        len({r["vector_sha256"] for r in rows}),
    )
    print("first exclusion", Counter(r["first"] for r in rows))
    print("structural only", Counter(r["structural"] for r in rows))
