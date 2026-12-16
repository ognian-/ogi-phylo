"""Upper certificate on the d8 frozen bank plus all <=9-terminal q and incidence rows."""

import argparse
from pathlib import Path

import numpy as np
import reach_records as rr
from directed_oracle import native, parse_tree
from resume_bridge_cap import excess


def limit(states, tips):
    # Retention can reduce the alphabet. Include every possible smaller size.
    return max(
        tips - (tips + j - 1) // j - j + 1 for j in range(1, min(states, tips) + 1)
    )


def cost(children, root, letters, ua):
    changes = 0

    def visit(i):
        nonlocal changes
        if not children[i]:
            return {letters[i]}
        a = visit(children[i][0])
        for j in children[i][1:]:
            b = visit(j)
            changes += int(not bool(a & b))
            a = (a & b) or (a | b)
        return a

    price = int(ua not in visit(root))
    return price + changes


def run(q, out):
    folder = q.parent / rr.SHIFT / "records/d8/expanded"
    p = folder / "bank.txt"
    rr.read(p, rr.OLD)
    witness = q.parent / "atg-construct.Ds7nvgQZ/natural/d8/run/witness.pb"
    rr.read(witness, "065075adb1ad9b1301fa3d381510bc2a6aff48f5f083ac6a2a155eded895a870")
    y, base = excess(folder / "source.pb", witness)
    bank = rr.banks.load(p)
    codes = rr.columns(*rr.data(folder / "source.pb"))
    old = rr.read(
        q.parent / rr.RESUME / "bridge/d8-cap.txt",
        "9d0a3d6c509718f1509eecb3351d67c32aed730d1de7b382473454e773b0a83d",
    )
    point = rr.banks.decode(old, b"POINTS2")
    point[0, 3493 - 1] += 1
    point[0, 11903 - 1] -= 1
    clipped = np.minimum(y, [limit(len(set(code)), 9) for code in codes])
    rr.require(
        len(point) == 1 and (point[0, : bank.sites] >= clipped).all(), "all projections"
    )
    rr.require(base == bank.base and int(bank.verify(point)[0]) == 2213, "bank ceiling")
    graph = native(witness)
    obs, children, root, *_ = parse_tree(graph, literal=True)
    names = {name: i + 1 for i, name in enumerate(sorted(obs))}
    labels = {
        j: names[graph.names[j]]
        for j in range(len(graph.names))
        if graph.names[j] in names
    }
    convex = 0
    for i, (tag, _) in enumerate(rr.refit.names(p)[0]):
        if tag != "b":
            continue
        sites = [int(t) for t in bank.rows[i].indices if t < bank.sites]
        words = list(zip(*(codes[t] for t in sites), strict=True))
        scores = cost(
            children, root, {j: words[t] for j, t in labels.items()}, words[0]
        )
        rr.require(scores == len(set(words)) - 1, "non-convex block")
        convex += 1
    rr.require(convex == 216, "incomplete block census")
    out.write_bytes(rr.banks.wire(point))
    print(
        "Blocks",
        convex,
        "witness",
        int(base + y.sum()),
        "clipped",
        int(base + clipped.sum()),
        "point",
        int(bank.verify(point)[0]),
    )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("output", type=Path)
    args = cli.parse_args()
    run(args.archive.resolve(), args.output)
