"""Small exact penalty circuit on the nominated Startmat contacts."""

import argparse
import json
from collections import Counter
from itertools import combinations
from pathlib import Path
from time import process_time

from d1_contacts import DIGESTS, Menu, digest, dump, load
from d2_circuit import ADD, MUL, VAR, compile_panel
from d2_frozen import local
from d2_frozen_rank import combine, proper


def select(menu, roots, vocab):
    """Charge each supporting singleton for the changes actually displaced."""
    cache = {}
    mult = menu.weights(range(len(menu.ref)))

    def row(tree):
        _p, _, kids = tree
        if id(tree) in cache:
            return cache[id(tree)]
        costs = Counter()
        if kids:
            votes = {}
            for child in kids:
                costs.update(row(child))
                for site, mask in child[1]:
                    ref = menu.ref[site]
                    if site not in votes:
                        votes[site] = [
                            len(kids) if ref == b else 0 for b in (1, 2, 4, 8)
                        ]
                    for j, b in enumerate((1, 2, 4, 8)):
                        votes[site][j] += int(bool(mask & b)) - (ref == b)
            for s, t in votes.items():
                if len(kids) > max(t):
                    costs[s] += mult[s] * (len(kids) - max(t))
        cache[id(tree)] = costs
        return costs

    def total(price, tree):
        c = row(tree).copy()
        for s, b in tree[1]:
            if not menu.ref[s] & b:
                c[s] += mult[s]
        assert c.total() == price
        return c

    frequency = Counter()
    for p, prices in roots:
        baseline = total(*prices[()])
        for marks, (score, tree) in prices.items():
            if len(marks) != 1 or marks[0] not in vocab or score >= prices[()][0]:
                continue
            gains = baseline - total(score, tree)
            frequency.update(gains)
    return sorted(frequency, key=lambda s: (-frequency[s], s)), frequency


def restrict(circuit, required, allowed):
    """Expand only monomials from a downward-closed set. Release dead tables."""
    label = {a: 1 << i for i, a in enumerate(allowed)}
    mask = lambda t: sum(label[a] for a in t)
    wanted = {
        mask(t)
        for s in required
        for k in range(1, len(s) + 1)
        for t in combinations(s, k)
    }
    targets = {mask(t): t for t in required}
    values = {s: [0, 0] for s in required}
    uses = Counter()
    roots = {
        g: max(circuit.baseline - c, 0)
        for (d, c, _), g in circuit.roots.items()
        if d in (3, 4)
    }
    live = circuit.live(roots)
    for g in live:
        op, a, b = circuit.gates[g]
        if circuit.degree_at[g] and op in (ADD, MUL):
            uses[a] += 1
            uses[b] += 1
    tables = {}
    spent = 0
    peak = 0
    for g in live:
        op, a, b = circuit.gates[g]
        if not circuit.degree_at[g]:
            row = {0: circuit.count[g]}
        elif op == VAR:
            row = {label[a]: 1}
        else:
            left = tables[a]
            right = tables[b]
            if op == ADD:
                row = left.copy()
                for s, c in right.items():
                    row[s] = row.get(s, 0) + c
                spent += len(left) + len(right)
            else:
                row = {}
                spent += len(left) * len(right)
                for x, c in left.items():
                    for y, d in right.items():
                        key = x | y
                        if key in wanted:
                            assert not x & y
                            row[key] = row.get(key, 0) + c * d
            for child in (a, b):
                uses[child] -= 1
                if not uses[child]:
                    del tables[child]
        if g in roots:
            for t, n in row.items():
                if t in targets:
                    w = values[targets[t]]
                    w[0] += n * roots[g]
                    w[1] += n
        if uses[g]:
            tables[g] = row
        peak = max(peak, len(tables))
        if spent > 100_000_000:
            raise RuntimeError("restricted expansion cap")
    return values, {"operations": spent, "peak_tables": peak}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("out", type=Path)
    parser.add_argument("--reuse-sites", action="store_true")
    args = parser.parse_args()
    root = args.out
    path = root / "context-2.json"
    start = process_time()
    results = json.loads(path.read_text())
    assert tuple(results["inputs"]) == DIGESTS
    trial, _, _ = combine(results["contexts"], False, True)
    candidates = [k for k in trial if len(k) in (3, 4) and proper(trial, k) == 0]
    allowed = sorted(set().union(*candidates))
    menu = Menu(load())
    compiled = process_time()
    if args.reuse_sites:
        old = json.loads((root / "pilot-options.json").read_text())
        assert old["context"] == digest(path) and old["allowed"] == allowed
        chosen = old["axes"]
    else:
        roots, stats = local(menu, range(len(menu.ref)))
        solved = process_time()
        sites, frequency = select(menu, roots, set(allowed))
        chosen = sites[:4]
        print("axes", sites, "counts", frequency, flush=True)
        stats.update(
            setup_cpu=compiled - start,
            solver_cpu=solved - compiled,
            select_cpu=process_time() - solved,
        )
        dump(
            root / "pilot-options.json",
            {
                "context": digest(path),
                "allowed": allowed,
                "axes": chosen,
                "frequency": frequency,
                "stats": stats,
            },
        )

    baseline = min(g["base"] for g in results["contexts"])
    target = min(
        (g["base"], g["root"]) for g in results["contexts"] if g["base"] > baseline
    )[1]
    menu.tops = [p for p in menu.tops if menu.rank[p] == target]
    assert len(menu.tops) == 1
    model = compile_panel(menu, chosen, allowed, degree=4)
    print("conditional root", target, model.stats, model.minima, flush=True)
    t = process_time()
    values, stats = restrict(model, candidates, allowed)
    transfer = process_time() - t
    checks = []
    for degree in (3, 4):
        rows = [s for s in candidates if len(s) == degree]
        for s in sorted({min(rows), max(rows), max(rows, key=lambda s: values[s][0])}):
            control = model.inspect(s)
            assert values[s] == [control["weight"], control["count"]]
            checks.append(s)
        print(
            degree,
            len(rows),
            sum(values[s][0] > 0 for s in rows),
            sum(values[s][1] > 0 for s in rows),
            flush=True,
        )
    dump(
        root / "pilot-prices.json",
        {
            "options": digest(root / "pilot-options.json"),
            "stats": model.stats,
            "minima": model.minima,
            "root": target,
            "expansion": stats,
            "solver_cpu": transfer,
            "checks": checks,
            "rows": [(s, *values[s]) for s in sorted(values)],
        },
    )


if __name__ == "__main__":
    main()
