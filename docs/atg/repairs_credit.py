"""Replace every center bonus by older bonuses with identical site usage."""

import argparse
from fractions import Fraction
from functools import cache
from itertools import combinations
from pathlib import Path

import bundles_integer_audit as audit
from construct_records import encode, require
from cursors_cover_triples import nullity
from turns_credit import pair_value


def compare(root):
    folder = root / "branch/issued"
    source, proof = folder / "source.pb", folder / "proof.txt"
    checked = audit.audit(source, proof)
    header, data = audit.rp.receipt(proof.read_text())
    _, weights, _, _, _ = audit.rp.residue.read_receipt(proof)
    graph = audit.rp.native(source)
    raw, *_ = audit.rp.parse_tree(graph)
    tips = [dict(tip) for tip in raw.values()] + [{}]
    ref = [1 << b"ACGT".index(v) for v in graph.reference.upper()]

    @cache
    def labels(i):
        mapping = {}
        order = weights[i][0]
        words = [tuple(tip.get(s, ref[s - 1]) for s in order) for tip in tips]
        return [mapping.setdefault(w, len(mapping)) for w in words]

    def rank(ids):
        codes = zip(*(labels(i) for i in ids), strict=True)
        return nullity(
            sum(1 << (j * len(tips) + v) for j, v in enumerate(row)) for row in codes
        )

    # With one unit of each projection available, fractional mixing with
    # a triple can only interpolate between that triple and the best pairs.
    charge, leaves = {}, []
    for row in data["topology_certify_hybrid"]:
        tag = row["kind"]
        if tag == "leaf":
            leaves.append(row)
        elif tag == "g":
            require(
                all(i not in charge for i, _ in audit.terms(row)), "indirect center"
            )
        elif tag == "u":
            (a, b), (a2, c) = audit.terms(row)
            require(a == a2, "center mismatch")
            ids = a, b, c
            pairs = pair_value([rank(pair) for pair in combinations(ids, 2)])
            charge[row["ordinal"]] = (
                row["index"],
                row["index"] - pairs,
                row["index"] - max(pairs, rank(ids)),
            )
    target = header["hybrid_lower"] - 1
    require(len(charge) == 35 and target == 627, "different center proof")
    summary = {}
    for j, name in enumerate(("premises", "pairs", "pairs_or_triple")):
        active = set()
        used = failed = 0
        bounds, losses = [], []
        for leaf, meta in zip(leaves, checked["leaves"], strict=True):
            terms = [(i, n) for i, n in audit.terms(leaf) if i in charge]
            active.update(i for i, n in terms)
            used += bool(terms)
            loss = sum(n * charge[i][j] for i, n in terms) * Fraction(1, leaf["d"])
            revised = Fraction(meta["bound"]) - loss
            bounds.append(revised)
            losses.append(loss)
            failed += revised <= target
        summary[name] = {
            "rows": len(charge),
            "used_rows": len(active),
            "stronger_rows": sum(charge[i][j] > 0 for i in active),
            "used_leaves": used,
            "weaker_leaves": sum(loss > 0 for loss in losses),
            "failed_leaves": failed,
            "max_loss": str(max(losses)),
            "min_after": str(min(bounds)),
        }
    return encode(
        {
            "proof": checked["proof"],
            "leaves": len(leaves),
            "target": target,
            "min_before": str(min(Fraction(m["bound"]) for m in checked["leaves"])),
            "replacement": summary,
        }
    )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("study", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    output = args.study / "release/credit.json"
    content = compare(args.study)
    if args.check:
        require(output.read_bytes() == content, "changed credit")
    else:
        with output.open("xb") as stream:
            stream.write(content)
    print(content.decode())
