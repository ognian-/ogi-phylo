"""Coarsen sibling boxes while keeping an exact floor and all verified labels."""

import argparse
from collections import Counter
from fractions import Fraction
from pathlib import Path

import numpy as np
from bundles_integer_audit import audit, replay
from construct_records import encode, require, sha
from futures_split_local import bi, cap_value, solve
from repairs_branch import read
from turns_branch import load


def render(original, tree, index, slots):
    text = original.read_text().splitlines()
    start = next(
        i
        for i, s in enumerate(text)
        if s.startswith("topology_certify_hybrid ") and " kind=split " in s
    )
    end = next(i for i, s in enumerate(text) if s.startswith("topology_certify_end "))
    lines = []

    def visit(t):
        head = f"topology_certify_hybrid S ordinal={slots + len(lines)} "
        if type(t[0]) is int:
            j, k, l, r = t
            lines.append(head + f"kind=split index={j} k={k}")
            visit(l)
            visit(r)
        else:
            body = ",".join(
                f"{i}:{v}" for i, v in sorted((index[str(j)], q) for j, q in t)
            )
            lines.append(head + f"kind=leaf d={bi.UNIT} terms={body}")

    visit(tree)
    require(f"ordinal={slots} " in text[start], "first node")
    first = next(i for i, s in enumerate(text) if s.startswith("topology_certify S "))
    for field, v in (("hybrid_nodes", 0), ("hybrid_rows", slots)):
        tag = f"{field}={end - start + v}"
        require(tag in text[first], "node count")
        text[first] = text[first].replace(tag, f"{field}={len(lines) + v}")
    text[start:end] = lines
    return "\n".join(text) + "\n"


def validate(original, out):
    raw = (original / "proof.txt").read_bytes()
    result = (out / "proof.txt").read_bytes()
    prior = read(original / "ordinal.json")
    verified = read(out / "audit.json")
    require(
        sha(raw) == prior["proof"] == read(original / "binding.json")["proof"], "parent"
    )
    require(
        sha(result) == verified["proof"] == read(out / "replay.json")["proof"], "check"
    )
    require(verified["source"] == sha((original / "source.pb").read_bytes()), "source")

    def premises(data):
        return [
            s
            for s in data.splitlines()
            if not (
                s.startswith(b"topology_certify S ")
                or (
                    s.startswith(b"topology_certify_hybrid ")
                    and (b" kind=split " in s or b" kind=leaf " in s)
                )
            )
        ]

    fixed = premises(raw)
    require(fixed == premises(result), "altered premises")
    stats = read(out / "stats.json")
    for record, expected in zip(verified["leaves"], stats["leaves"], strict=True):
        require(
            record["route"] == expected["route"]
            and Fraction(record["bound"]) * bi.UNIT >= expected["n"] >= stats["floor"],
            "exact expanded bound",
        )
    summary = {
        "proof": verified["proof"],
        "parent": prior["proof"],
        "premises": sha(b"\n".join(fixed)),
        "leaf_count": len(verified["leaves"]),
        "rows": verified["rows"],
        "floor": stats["floor"],
    }
    print(summary, flush=True)
    (out / "inheritance.json").write_bytes(encode(summary))
    (out / "ordinal.json").write_bytes(
        encode({"proof": verified["proof"], "map": prior["map"]})
    )


def run(a):
    b, _ = load(a.prefix)
    tree = read(a.tree)
    threshold = min(p["n"] for p in bi.assess(b, 627, tree))
    stats = Counter()

    def visit(node, bounds):
        if type(node[0]) is not int:
            return node
        j, k, l, r = node
        left = visit(l, bounds + [(j, k, True)])
        right = visit(r, bounds + [(j, k, False)])
        if type(left[0]) is not int and type(right[0]) is not int:
            stats["tested"] += 1
            ids = np.array(sorted(bi.terms(left) | bi.terms(right)))
            m, _, n = solve(b, ids, bounds)
            stats["pivots"] += n
            value = cap_value(b, m, bounds, 252)
            if value > 627 * bi.UNIT:
                stats["above_627"] += 1
            if value >= threshold:
                stats["enough"] += 1
                return m
        return [j, k, left, right]

    folded = visit(tree, [])
    leaves = bi.assess(b, 627, folded)
    require(min(p["n"] for p in leaves) >= threshold, "floor")
    print(stats, len(leaves), flush=True)
    a.out.mkdir()
    (a.out / "tree.json").write_bytes(encode(folded))
    (a.out / "stats.json").write_bytes(
        encode({"floor": threshold, "leaves": leaves, "stats": stats})
    )
    orig = a.original / "proof.txt"
    ordinal = read(a.original / "ordinal.json")
    require(
        sha(orig.read_bytes())
        == ordinal["proof"]
        == read(a.original / "replay.json")["proof"],
        "proof",
    )
    text = render(orig, folded, ordinal["map"], len(ordinal["map"]))
    (a.out / "proof.txt").write_text(text)
    (a.out / "source.pb").write_bytes((a.original / "source.pb").read_bytes())
    native = replay(a.out, a.binary)
    (a.out / "replay.json").write_bytes(encode(native))
    verify = audit(a.out / "source.pb", a.out / "proof.txt")
    require(verify["lower"] == 628 and len(verify["leaves"]) == len(leaves), "audit")
    (a.out / "audit.json").write_bytes(encode(verify))
    validate(a.original, a.out)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    for key in ("prefix", "tree", "original", "out", "binary"):
        cli.add_argument(key, type=Path)
    cli.add_argument("--check", action="store_true")
    a = cli.parse_args()
    if a.check:
        validate(a.original, a.out)
    else:
        run(a)
