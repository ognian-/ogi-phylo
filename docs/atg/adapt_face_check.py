"""Check an extended face packing against its complete finite dual and native proof."""

import argparse
import json
from fractions import Fraction as Q
from math import ceil
from pathlib import Path

import flow_records as history
import hybrid
import hybrid_search
import native_hybrid
from adapt_face import record
from adapt_face_bank import CASES, PREVIOUS, ROOT, add, load, spec_for
from adapt_face_lp import Face
from flow_records import read, require, sha
from response_records import ingredients, prior
from response_records_pool import upper


def decode(point):
    return {k if type(k) is int else tuple(k): Q(v) for k, v in point}


def dual(ledger, rows, point, z):
    # Prefer the same small rational grid as the packing whenever it works.
    for factor in [1, 2, 6, 12, 60, 420, 2520]:
        d = z.denominator * factor
        p = {k: round(float(v) * d) for k, v in point.items()}
        if sum(v for k, v in p.items() if type(k) is int) != (z - ledger.base) * d:
            continue
        if min(p.values()) >= 0 and all(
            sum(v * p.get(k, 0) for k, v in a.items()) >= h * d
            for a, h in rows.values()
        ):
            return z, [[k, str(Q(v, d))] for k, v in p.items() if v]
    return upper(ledger, rows, point)


def verify_dual(ledger, rows, point, top):
    p = decode(point)
    require(min(p.values()) >= 0 and len(p) == len(point), "invalid point")
    require(
        all(sum(c * p.get(k, 0) for k, c in a.items()) >= h for a, h in rows.values()),
        "dual infeasible",
    )
    require(
        ledger.base + sum(v for k, v in p.items() if type(k) is int) == top, "objective"
    )


def packing(ledger, rows, old, numeric):
    if numeric <= float(Q(old["total"])) + 1e-8:
        return {"total": old["total"], "terms": old["terms"]}
    z, masses, _ = hybrid_search.propose(ledger, rows)
    if z <= Q(old["total"]):
        return {"total": old["total"], "terms": old["terms"]}
    ordinary = {k: m for k, m in masses.items() if k[0] != "q"}
    subtotal = hybrid.exact(
        ledger.base, {k: (*rows[k], m) for k, m in ordinary.items()}
    )[0]
    proposal = hybrid_search.encode(ledger, rows, ordinary, subtotal)
    proposal["terms"].extend(
        [*k, m.numerator, m.denominator] for k, m in masses.items() if k[0] == "q"
    )
    proposal["total"] = str(z)
    return proposal


def check(name, folder, binary, bank):
    spec = spec_for(name)
    ledger, rows, old = bank
    shapes = json.loads((folder / "shapes.json").read_text())
    pool = {}
    add(pool, shapes)
    goal = Q(old["total"])
    val, point, _ = Face(rows, goal - ledger.base).solve(pool)
    numeric = val + ledger.base
    print(name, "numeric", numeric, flush=True)
    rows = rows | pool
    proof = packing(ledger, rows, old, numeric)
    record(folder / "accepted.json", {name: proof})
    z = Q(proof["total"])
    top, vector = dual(ledger, rows, point, z)
    if top > z and goal == z:
        # Keep the equalities of the original bank and the binding
        # proposals. The final adversarial point can have ample slack
        # on every new row. The rational check below covers both cases.
        last = json.loads((folder / "points.json").read_text())[-1]
        point = {k if type(k) is int else tuple(k): v for k, v in last}
        vector = rationalize(rows, point, goal, ledger.base)
        top = goal
    verify_dual(ledger, rows, vector, top)
    require(top >= z >= goal, "LP sandwich")
    record(folder / "dual.json", {"total": str(top), "point": vector})
    owner, digest = prior.COLD[name]
    source = spec["lower_source_file_sha256"]
    (folder / "source.pb").write_bytes(read(ROOT / owner / "source.pb", source))
    original = read(ROOT / owner / "certify.stdout", digest)
    receipt = native_hybrid.attach(original.decode(), proof).encode()
    (folder / "proof.txt").write_bytes(receipt)
    (folder / "logs").mkdir(exist_ok=True)
    result = history.verify(
        folder.parent, binary, folder, spec, name, source, sha(receipt)
    )
    require(result["lower"] == ceil(z), "unexpected native lower")
    summary = {
        "case": name,
        "history": int(spec["lower"]),
        "old": str(goal),
        "rows": len(rows),
        "added": len(pool),
        "packing": str(z),
        "dual": str(top),
        "gap": str(top - z),
        "verified": result["lower"],
        "ceiling": ceil(top),
        "gain": result["lower"] - int(spec["lower"]),
        "binary": sha(binary.read_bytes()),
        "verified_receipt": result,
        **ingredients(folder / "proof.txt"),
    }
    record(folder / "check.json", summary)
    print(name, summary["verified"], summary["ceiling"], float(top - z), flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("out", type=Path)
    parser.add_argument("cases", nargs="+", choices=CASES)
    parser.add_argument("--binary", type=Path, default=PREVIOUS / "build2/larch3")
    opts = parser.parse_args()
    for case in opts.cases:
        folder = opts.out / case
        check(case, folder, opts.binary.resolve(), load(case, folder))


def rationalize(rows, point, goal, base):
    """Snap a slack witness onto the exact old optimal face.

    Preserve the objective and near-tight original rows. Echelon solve
    only on positive variables. Round free coordinates, solve for pivots,
    then recheck every inequality (including all new columns) separately.
    """
    from collections import Counter

    eps = 1e-7
    active = []
    degree = Counter()
    for a, h in rows.values():
        if abs(sum(float(c) * point.get(k, 0) for k, c in a.items()) - float(h)) < eps:
            row = {k: Q(c) for k, c in a.items() if k in point}
            if row:
                active.append((row, Q(h)))
                degree.update(row.keys())
    active.sort(key=lambda t: len(t[0]))
    active.append(({k: Q(1) for k in point if type(k) is int}, goal - base))
    pivots = {}
    for row, h in active:
        while row:
            pivot = next((k for k in row if k in pivots), None)
            if pivot is None:
                pivot = min(row, key=degree.get)
                scale = row.pop(pivot)
                pivots[pivot] = ({k: c / scale for k, c in row.items()}, h / scale)
                h = 0
                break
            factor = row.pop(pivot)
            rule, target = pivots[pivot]
            h -= factor * target
            for k, c in rule.items():
                v = row.get(k, 0) - factor * c
                if v:
                    row[k] = v
                else:
                    row.pop(k, None)
        require(not h, "inconsistent exact equations")
    x = {k: Q(round(v * 10**10), 10**10) for k, v in point.items() if k not in pivots}
    for k, (row, target) in reversed(pivots.items()):
        x[k] = target - sum(c * x[j] for j, c in row.items())
    return [[k, str(v)] for k, v in x.items() if v]


if __name__ == "__main__":
    main()
