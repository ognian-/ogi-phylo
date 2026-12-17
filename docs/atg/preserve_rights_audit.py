"""Enumerate the two physical opening languages using complete named clade sets."""

import argparse
import json
from collections import defaultdict
from functools import cache
from itertools import batched, product
from pathlib import Path

import numpy as np

from foundry_policy_common import layout
from preserve_rights import (
    SEED,
    Pair,
    digest,
    ft,
    native,
    read_rows,
    require,
    rights,
    rotate,
    table,
    template,
)
from preserve_rights_open import ordered, verify_pins


def signature(t, tips):
    def visit(v):
        if isinstance(v, str):
            return tips[v], frozenset()
        children = [visit(u) for u in v]
        full = sum(k for k, _ in children)
        return full, frozenset([full]).union(*(s for _, s in children))

    return visit(t)[1]


def enumerate_clades(edges):
    groups = defaultdict(lambda: defaultdict(set))
    for node, slot, child in edges:
        groups[node][slot].add(child)

    @cache
    def visit(node):
        if isinstance(node, int):
            return (frozenset(),)
        options = [
            [v for child in variants for v in visit(child)]
            for variants in groups[node].values()
        ]
        include = frozenset() if node is None else frozenset([sum(groups[node])])
        return tuple(include.union(*choice) for choice in product(*options))

    return visit(None)


def compare(thin, broad):
    c = thin["case"]
    require(
        c == broad["case"] and thin["arm"] == "thin" and broad["arm"] == "broad",
        "order",
    )
    for field in (
        "anchor",
        "target",
        "scaffold",
        "debt",
        "free",
        "admission",
        "optima",
    ):
        require(thin[field] == broad[field], ("mismatch", field))
    x = ft.data(f"literal-{SEED}/{c}")
    tips = {label: 1 << i for i, label in enumerate(sorted(x["leaves"]))}
    s = template(json.loads(thin["scaffold"]))
    target, anchor = int(thin["target"]), int(thin["anchor"])
    old = signature(ft.tree(x, 0, 0), tips)
    x = rotate(x, target, anchor)
    model = Pair(x, s)
    projected = model.support(np.array([int(r["matched"]) for r in [thin, broad]]))
    book = {old: -1}
    for v in np.flatnonzero(projected.any(axis=0)):
        book[signature(layout(s, ft.tree(x, 0, int(v))), tips)] = int(v)
    alternatives = []
    witnesses = []
    for r, expected in zip([thin, broad], projected, strict=True):
        folder = Path(r["snapshot"])
        require(
            digest(folder / "source.pb") == r["pin"]
            and digest(folder / "witness.pb") == r["sha256"],
            "stale source",
        )
        edges = rights(native(folder / "source.pb"), tips)
        witnesses.append(rights(native(folder / "witness.pb"), tips))
        forms = enumerate_clades(edges)
        codes = {book[t] for t in forms}
        require(
            len(forms) == len(codes) == int(r["paths"]), "repeated clade derivation"
        )
        require(
            codes == {-1, *map(int, np.flatnonzero(expected))}, "unexpected topology"
        )
        alternatives.append(codes)
    require(alternatives[0] < alternatives[1], "strictly nested topology support")
    require(
        witnesses[0] == witnesses[1]
        and ordered(Path(thin["witness"])) == ordered(Path(broad["witness"])),
        "different incumbent",
    )
    th, br = alternatives
    return {
        "case": c,
        "debt": thin["debt"],
        "exact_bytes": thin["same_bytes"],
        "edges": len(witnesses[0]),
        "thin": len(th),
        "broad": len(br),
        "new": len(br - th),
        "additional": ",".join(map(str, sorted(br - th))),
    }


def run(archive, check):
    root = archive / "rights"
    verify_pins(root / "ready.json")
    rows = [
        compare(*pair)
        for pair in batched(read_rows(root / "roster.tsv"), 2, strict=True)
    ]
    path = root / "audited.tsv"
    table(path, rows, check=check or path.exists())
    print(len(rows), sum(int(r["new"]) for r in rows), digest(path))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.archive.resolve(), args.check)
