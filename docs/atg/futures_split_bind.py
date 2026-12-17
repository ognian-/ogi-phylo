"""Bind selected projection labels to a replayed receipt and exact integer panels."""

import argparse
from collections import Counter
from fractions import Fraction
from pathlib import Path

import numpy as np
from construct_records import encode, require, sha
from preserve_branch import bi
from residue import read_receipt
from stitches_branch import panel, read
from stitches_branch_price import weighted
from turns_branch import load


def group(paths):
    return {str(p): sha(p.read_bytes()) for p in paths}


def bind(record, text, weights, ordinal):
    kind, sets, costs, r, sub = weighted(record)
    fields = dict(item.split("=", 1) for item in text.split()[2:])
    require(
        int(fields["ordinal"]) == ordinal and fields["kind"] == kind, "receipt ordinal"
    )
    if kind == "w":
        terms = [int(fields["index"])]
    else:
        require(int(fields["index"]) == r, "bonus")
        parts = [list(map(int, p.split(":"))) for p in fields["terms"].split(",")]
        require(len({i for i, j in parts}) == 1, "anchor")
        terms = [parts[0][0]]
        if kind == "h":
            require([j - 1 for i, j in parts] == sub, "conditional")
        else:
            terms.extend(j for i, j in parts)
    source = {tuple(key): d for key, d in zip(sets, costs, strict=True)}
    actual = []
    for i in terms:
        coeff, d = weights[i]
        key = tuple(sorted(j - 1 for j in coeff))
        require(
            all(v == 1 for v in coeff.values()) and key in source and source[key] <= d,
            "weighted support",
        )
        actual.append(key)
    require(set(source) == set(actual) and len(terms) == len(source), "ordinal map")
    if kind in ("f", "u"):
        require(tuple(sets[0]) == actual[0], "center")
    return kind


def run(a):
    receipt = a.receipt / "proof.txt"
    proof = sha(receipt.read_bytes())
    replay = read(a.receipt / "replay.json")
    audit = read(a.receipt / "audit.json")
    require(
        proof == audit["proof"] == replay["proof"]
        and audit["lower"] == int(replay["receipt"]["lower_bound"]) == 628
        and replay["receipt"]["accepted"] == "1",
        "proof",
    )
    carried = read(a.cover)
    archive = set(carried["selected"])
    selected = set(carried.get("cover", archive))
    require(selected <= archive, "archive")
    old = set(read(a.old / "total.json")["selected"])
    require(old <= selected, "previous coverage")
    paid = bi.terms(read(a.tree))
    base = read(a.prefix.with_suffix(".info"))["prior"]
    extra = sorted(i for i in archive | paid if i >= base)
    labels = read(a.prefix.with_suffix(".extra"))
    ordinary = [
        s
        for s in receipt.read_text().splitlines()
        if s.startswith("topology_certify_hybrid ")
        and not any(f" kind={k} " in s for k in ("split", "leaf", "g"))
    ]
    start = len(ordinary) - len(extra)
    meta = read(a.receipt.with_name(a.receipt.name + "-inputs") / "mapping.json")
    require(start == meta["ordinary"], "ordinary")
    ordinal = {
        i: slot if slot < start else slot + len(extra)
        for slot, i in enumerate(meta["basis"])
    }
    ordinal.update({i: slot for slot, i in enumerate(extra, start)})
    require(
        (archive | paid) <= set(ordinal)
        and set(ordinal.values()) == set(range(audit["rows"])),
        "ordinal map extent",
    )
    weights = read_receipt(receipt)[1]
    kinds = {}
    mapped = {}
    for slot, i in enumerate(extra, start):
        kinds[i] = bind(labels[i - base], ordinary[slot], weights, slot)
        if i in selected:
            mapped[i] = ordinary[slot]
    require(set(mapped) == selected, "all selected")
    b, _ = load(a.prefix)
    ids = np.array(sorted(selected), dtype=int)
    require(
        b.rows[ids, 667:].nnz == 0 and b.rows[ids].sum(axis=1).max() < 10**6,
        "integer range",
    )
    previous = [
        a.old / ("total" + (f".{i}" if i else "") + ".points") for i in range(14)
    ]
    groups = {"previous": previous}
    for name in ("d2", "d3", "d4"):
        if name not in carried:
            continue
        paths = []
        for path, digest in read(a.prefix.with_name(name + ".json"))["panels"]:
            f = a.prefix.with_name(path)
            require(sha(f.read_bytes()) == digest, "panel digest")
            paths.append(f)
        groups[name] = paths
    if "hot" in carried:
        groups["hot"] = [a.prefix.with_name("hot.point")]
    details = {}
    for name, paths in groups.items():
        x = panel(paths)
        hit = b.rows[ids] @ x.T < b.rhs[ids, None]
        alive = np.flatnonzero(~hit.any(axis=0)).tolist()
        expected = [] if name == "previous" else read(a.cover)[name]
        require(alive == expected, "coverage")
        details[name] = {
            "size": len(x),
            "live": alive,
            "panels": group(paths),
            "hits": {
                int(i): np.flatnonzero(h).tolist()
                for i, h in zip(ids, hit, strict=True)
                if h.any()
            },
        }
    require(
        details["previous"]["size"] == 861
        and details["d2"]["size"] == 55
        and details["d3"]["size"] == 500,
        "panel size",
    )
    values = {s["route"]: Fraction(s["bound"]) for s in audit["leaves"]}
    result = read(a.tree.with_suffix(".info"))["scores"]
    require(
        len(values) == len(result)
        and all(
            values[p["route"]] * bi.UNIT >= (p["prior"] if p["kept"] else p["trial"])
            for p in result
        ),
        "payment binding",
    )
    fresh = 1211872
    summary = {
        "archive": len(archive),
        "selected": len(selected),
        "paid": len(paid),
        "paid_protection": len(paid & selected),
        "new_paid": Counter(kinds[i] for i in paid if i >= fresh),
        "new_protection": Counter(kinds[i] for i in selected if i >= fresh),
        "min": str(min(values.values())),
        "max": str(max(values.values())),
        "leaves": len(values),
        "alive": {k: len(v["live"]) for k, v in details.items()},
    }
    (a.receipt / "ordinal.json").write_bytes(encode({"proof": proof, "map": ordinal}))
    print(summary, flush=True)
    (a.receipt / "binding.json").write_bytes(
        encode(
            {"proof": proof, "summary": summary, "ordinals": mapped, "panels": details}
        )
    )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    for key in ("old", "prefix", "cover", "tree", "receipt"):
        cli.add_argument(key, type=Path)
    run(cli.parse_args())
