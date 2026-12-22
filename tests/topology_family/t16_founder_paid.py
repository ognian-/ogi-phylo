"""T16 paid preflight only. No third edits are generated, scored or inspected."""

import argparse
from hashlib import sha256
from pathlib import Path
from random import Random

from a15_founder import Experiment, check, nodes, parse, table, tags
from a15_founder_native import read
from a15_founder_orders import changed, menu

COMMON = "lineage start group score "
ACTIONS = COMMON + "id cut graft parent value box eight profiles splits key displaced"
ORDERS = (COMMON + "a b cut_a graft_a cut_b graft_b after_a after_b after_ab box eight key profiles splits "
          "removed added disjoint")


def prefix(e, row, out):
    e.work.clear()
    name = row["start"]
    clades = parse(row["clades"])
    tree = e.read(clades)
    score = e.score(tree)
    check(int(row["score"]) == score and row["key"] == tree.key.hex(), "start mismatch")
    base = {x.mask: x for x in nodes(tree) if x.left}
    seed = int.from_bytes(sha256(name.encode()).digest()[:8], "little")
    edits, scans = menu(e, tree, Random(seed))
    check(len(edits) == 24 and len(scans) == 590, "wrong menu size")
    inputs, orders = [], []
    head = [row["lineage"], name, row["group"], score]
    chosen = {a: i for i, (_, a, _, _) in enumerate(edits)}
    nni = [[chosen.get(act, ""), f"{act[0]:x}", f"{act[1]:x}", f"{p:x}", v]
           for v, act, p, _ in scans]
    table(out / "menus" / f"{name}.tsv", "id cut graft parent score", nni)
    for i, (v, act, p, t) in enumerate(edits):
        data = head + [i, *[f"{a:x}" for a in (*act, p)]]
        if t is None:
            check(e.move(tree, act) is None, "foreign dormant action")
            inputs.append(data + [None] * 7)
            continue
        cur, profile, splits = changed(t, base)
        inputs.append(data + [v, *e.labels(cur.keys()), tags(profile), tags(splits),
                              t.key.hex(), len(clades - cur.keys())])
        for j, (u, other, q, _) in enumerate(edits):
            if i == j:
                continue
            entry = head + [i, j, *[f"{a:x}" for a in (*act, *other)], v, u]
            pair = e.move(t, other)
            if pair is None:
                orders.append(entry + [None] * 9)
                continue
            now, profiles, new = changed(pair, base)
            orders.append(entry + [e.score(pair), *e.labels(now.keys()), pair.key.hex(), tags(profiles),
                                   tags(new), tags(clades - now.keys()), tags(now.keys() - base.keys()),
                                   int(p & q == 0)])
    check(len(orders) == 414 and e.work["probe"] == 1010, "preflight probes")
    return inputs, orders, [name, seed, *[e.work[k] for k in ("probe", "illegal", "join", "reference")]]


def main(source, out):
    e = Experiment(source)
    paid = out / "paid"
    (paid / "menus").mkdir(exist_ok=True, parents=True)
    inputs, orders, stats = [], [], []
    for row in read(out / "starts.tsv"):
        acts, pairs, cost = prefix(e, row, paid)
        inputs.extend(acts)
        orders.extend(pairs)
        stats.append(cost)
    table(paid / "actions.tsv", ACTIONS, inputs)
    table(paid / "orders.tsv", ORDERS, orders)
    table(paid / "cost.tsv", "start seed probes illegal joins reference", stats)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("source", type=Path)
    p.add_argument("out", type=Path)
    args = p.parse_args()
    main(args.source, args.out)
