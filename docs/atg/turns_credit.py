"""What would fail if each triple in the d10 split were paid by its own best pairs?"""

import argparse
import json
from fractions import Fraction
from functools import cache
from itertools import combinations
from pathlib import Path

import bundles_integer_audit as audit
from construct_records import encode, require
from cursors_cover_triples import nullity
from turns_branch_unique import key


def pair_value(ranks):
    # Extreme points for three fractional matchings with unit vertex budgets
    # are one edge, the empty set and half of every edge.
    require(len(ranks) == 3 and min(ranks) >= 0, "pair ranks")
    return max(Fraction(max(ranks)), Fraction(sum(ranks), 2))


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
    bank = root / "branch"
    info = json.loads((bank / "pass6.info").read_bytes())
    count = info["rows"] - info["parent"]
    support = json.loads((bank / "pass6.extra").read_bytes())
    require(count == 884 and len(support) == info["rows"] - info["prior"], "bank")
    late = {key(v) for v in support[-count:]}
    require(len(late) == count, "late menu")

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

    charge, new, leaves = {}, set(), []
    for row in data["topology_certify_hybrid"]:
        tag = row["kind"]
        if tag == "leaf":
            leaves.append(row)
        elif tag == "g":
            require(
                all(i not in charge for i, _ in audit.terms(row)), "indirect triple"
            )
        elif tag == "t":
            (a, b), (_, c) = audit.terms(row)
            ids = a, b, c
            bonus = row["index"]
            require(rank(ids) >= bonus, "triple rank")
            pairs = pair_value([rank(pair) for pair in combinations(ids, 2)])
            i = row["ordinal"]
            charge[i] = bonus - pairs
            sites = [[s - 1 for s in weights[j][0]] for j in ids]
            if key((sites, [weights[j][1] for j in ids], bonus)) in late:
                new.add(i)
    target = header["hybrid_lower"] - 1
    summary = {}
    for name, ids in (
        ("all", set(charge)),
        ("late", new),
        ("earlier", set(charge) - new),
    ):
        active = set()
        used = failed = 0
        bounds = []
        for leaf, meta in zip(leaves, checked["leaves"], strict=True):
            terms = [(i, n) for i, n in audit.terms(leaf) if i in ids]
            active.update(i for i, n in terms)
            used += bool(terms)
            loss = sum(n * charge[i] for i, n in terms) * Fraction(1, leaf["d"])
            revised = Fraction(meta["bound"]) - loss
            bounds.append(revised)
            failed += revised <= target
        summary[name] = {
            "rows": len(ids),
            "used_rows": len(active),
            "used_leaves": used,
            "failed_leaves": failed,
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
