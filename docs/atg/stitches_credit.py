"""Hold the d10 split fixed and replace the new conditional and split bonuses."""

import argparse
from collections import Counter
from fractions import Fraction
from functools import cache
from itertools import combinations, permutations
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

    # Components for the two nested sets are allowed to choose different
    # completions in this control. Each debit spends that many unit premises.
    alphabet = (1, 2, 4, 8)
    obs = [{s: alphabet.index(v) for s, v in tip.items()} for tip in tips[:-1]]
    letters = [alphabet.index(v) for v in ref]

    def separate_levels(terms, bonus):
        counts = Counter(terms)
        result = 0
        for k in (1, 2):
            subset = sorted(t for t, n in counts.items() if n >= k)
            if subset:
                low, high = 0, bonus - result + 1
                while low + 1 < high:
                    mid = (low + high) // 2
                    try:
                        audit.rp.projection_hidden(
                            obs,
                            letters,
                            weights,
                            data["topology_certify_weight_row"],
                            subset,
                            mid,
                        )
                    except ValueError:
                        high = mid
                    else:
                        low = mid
                result += low
        return result

    charge, leaves = {}, []
    for row in data["topology_certify_hybrid"]:
        tag = row["kind"]
        if tag == "leaf":
            leaves.append(row)
        elif tag == "g":
            require(
                all(i not in charge for i, _ in audit.terms(row)), "indirect payment"
            )
        elif tag == "f":
            (a, b), (again, c) = audit.terms(row)
            require(a == again and row["index"] == 2, "expected two rank-one arms")
            ids = a, b, c
            older = max(
                pair_value([rank(pair) for pair in combinations(ids, 2)]),
                rank(ids),
                *(
                    audit.rp.center_bonus(labels(x), labels(y), labels(z))
                    for x, y, z in permutations(ids)
                ),
            )
            charge[row["ordinal"]] = (2, 2 - older, 0, 2 - older, 2 - older)
        elif tag == "h":
            value = row["index"]
            loss = value - separate_levels(audit.terms(row), value)
            charge[row["ordinal"]] = (value, 0, value, value, loss)
    target = header["hybrid_lower"] - 1
    require(len(charge) == 9 and target == 627, "different proof")
    summary = {}
    for j, name in enumerate(
        (
            "premises",
            "fiber_only",
            "hidden_only",
            "both",
            "both_with_independent_levels",
        )
    ):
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
