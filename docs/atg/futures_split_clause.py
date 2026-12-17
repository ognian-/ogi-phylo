"""Extract a necessary condition on five site excesses from one checked payment."""

import argparse
from pathlib import Path

import numpy as np
from construct_records import encode, require, sha
from futures_branch_roster import read_layer
from futures_split_fit import cap_value
from preserve_branch import bi
from stitches_branch import read
from turns_branch import load


def extract(b, node, box, target):
    # Replacing a box upper bound by the full cap is always safe. Keep a
    # condition only if dropping it would lose the strict inequality.
    cap = target - b.base
    require(all(left and k < cap for _, k, left in box), "upper bounds")
    live = box[:]
    for cond in box:
        other = [q for q in live if q != cond]
        if cap_value(b, node, other, cap) > target * bi.UNIT:
            live = other
    n = cap_value(b, node, live, cap)
    require(n > target * bi.UNIT, "failed strict bound")
    terms = []
    for j, k, left in live:
        shifted = [(i, u + int(i == j), side) for i, u, side in live]
        w = n - cap_value(b, node, shifted, cap)
        require(w > 0 and n - (cap - k) * w <= target * bi.UNIT, "inactive site")
        terms.append((j + 1, k, w))
    return {
        "target": target,
        "cap": cap,
        "bound": n,
        "threshold": n - target * bi.UNIT,
        "terms": terms,
    }


def run(a):
    proof = a.receipt / "proof.txt"
    ordinal = read(a.receipt / "ordinal.json")
    audit = read(a.receipt / "audit.json")
    replay = read(a.receipt / "replay.json")
    require(
        sha(proof.read_bytes()) == ordinal["proof"] == audit["proof"] == replay["proof"]
        and replay["receipt"]["accepted"] == "1",
        "proof",
    )
    lines = [
        line
        for line in proof.read_text().splitlines()
        if line.startswith("topology_certify_hybrid ")
        and (" kind=split " in line or " kind=leaf " in line)
    ]
    tree = read(a.tree)
    bounds = []
    for line in lines:
        if type(tree[0]) is not int:
            require(" kind=leaf " in line, "leaf")
            paid = sorted((ordinal["map"][str(i)], n) for i, n in tree)
            body = ",".join(f"{i}:{n}" for i, n in paid)
            require(
                line.endswith(f" d={bi.UNIT} terms={body}"), "leaf payment mismatch"
            )
            break
        j, k, left, _ = tree
        require(line.endswith(f" kind=split index={j} k={k}"), "split mismatch")
        bounds.append((j, k, True))
        tree = left
    require(len(bounds) == 6 and len(tree) > 0 and type(tree[0]) is not int, "path")
    b, _ = load(a.prefix)
    result = []
    for t in (628, 629):
        r = extract(b, tree, bounds, t)
        require(len(r["terms"]) == 5, "unexpected support")
        test = (
            np.vstack([read_layer(a.prefix.parent, key) for key in ("d2", "d3", "d4")])
            if t == 628
            else np.loadtxt(a.anchor, dtype=np.int64)[None, :]
        )
        require(
            (test[:, :667].sum(axis=1) == t - b.base).all() and (test >= 0).all(),
            "anchor",
        )
        values = sum(w * (test[:, j - 1] - k) for j, k, w in r["terms"])
        require((values >= r["threshold"]).all(), "necessary condition")
        r.update(checked=len(values), minimum=int(values.min()))
        result.append(r)
    print(result, flush=True)
    (a.receipt / "clause.json").write_bytes(
        encode({"denominator": bi.UNIT, "proof": ordinal["proof"], "rules": result})
    )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    for name in ("prefix", "tree", "receipt", "anchor"):
        cli.add_argument(name, type=Path)
    run(cli.parse_args())
