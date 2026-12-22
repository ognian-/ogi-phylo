"""Recompute the signed d10 cover and audit replay receipts without an LP solver."""
import argparse
from collections import Counter
from pathlib import Path

from a19_repack import ARCHIVES, check, parse, records, table
from a19_repack_rows import Bank, Conditions, PairProofs, CAP, DEN, LEVELS, domains, parse_terms


def verify(bank, cond, row, limit, cuts=()):
    # Rebuild a packing of inequalities in variables z = excess - unary floor.
    # Variables proved identically zero have no capacity restriction. The
    # objective and comparison use exact integers, even for failed attempts.
    loads, value = Counter(), 0
    dual = parse_terms(row["packing"])
    n = len(bank.rows)
    for k, price in dual.items():
        check(0 <= k < limit or n <= k < n+len(cuts), "unknown or unavailable term")
        if k >= n:
            body, b = cuts[k-n]
        else:
            body, b = bank.rows[k]
            b += int(k in cond.raised)
            check(b > 0, "inactive row")
        for i, c in body:
            b -= c*cond.paid.get(i, 0)
            if i not in cond.perfect:
                loads[i] += price*c
        value += price*b
    scale = int(row["denominator"])
    check(scale >= DEN and all(v <= scale*bank.copies[i] for i, v in loads.items()), "overspent price")
    check(scale == DEN or any(v > (scale-1)*bank.copies[i] for i, v in loads.items()), "wrong scale")
    value += scale*(bank.base+sum(bank.copies[i]*f for i, f in cond.paid.items()))
    check(value == int(row["numerator"]) and int(row["strict"]) == (value > CAP*scale),
          "incorrect objective or price decision")
    return value > CAP*scale


def advance(bank, root):
    data = domains(bank, root)
    cores = {}
    for method in ("minimum", "deletion"):
        rows = list(records(root / f"cores-{method}.tsv"))
        cores[method] = []
        for j, r in enumerate(rows):
            check(j == int(r["proof"]), "premise order")
            q = int(r["i"]), int(r["j"])
            a, b = parse(r["required"]), parse(r["forbidden"])
            check(q in bank.common and len(a)+len(b) == 1, "wrong or non-minimal premise")
            bank.check_core(q, a, b)
            cores[method].append((q, a, b))
    controls = set()
    rebuilt = {m: PairProofs(bank, m) for m in cores}
    order = sorted(data, key=lambda x: (-data[x][2], x))
    cases = records(root / "pair-use.tsv")
    prices = records(root / "prices.tsv")
    tally, usage, pivots, benefit, seen = (Counter() for _ in range(5))
    remaining, examples, details = {}, [], []
    total = sum(v[2] for v in data.values())
    for step, key in enumerate(order, 1):
        need, ban, mass, cells = data[key]
        cond = Conditions(bank, need, ban)

        for q in cond.pairs:
            r = next(cases)
            check((*key, *q) == tuple(int(r[x]) for x in ("box", "piece", "i", "j")), "uncovered pair")
            for method in cores:
                k = int(r[method])
                check(rebuilt[method].prove(q, need, ban) == k, "different hit index")
                item, must, omit = cores[method][k]
                check(k >= 0 and item == q and must <= need and omit <= ban, "foreign common premise")
                seen[method, k] += 1
            if key == (196, 193):
                controls.add(q)
        chosen = None
        for level in LEVELS:
            if chosen and step > 64:
                break
            r = next(prices)
            check((r["box"], r["piece"], r["level"]) == (*map(str, key), level), "wrong pricing order")
            if level == "trees":
                cond.strengthen(parse_terms(r["packing"]))
            decision = verify(bank, cond, r, bank.limit[level])
            usage[level] += 1
            pivots[level] += int(r["pivots"])
            if decision and not chosen:
                chosen = level
                tally[level] += 1
                benefit[level] += mass
            if step <= 64:
                examples.append((*key, level, r["numerator"], r["denominator"], r["strict"], r["pivots"]))
        if chosen is None:
            remaining[key] = data[key]
        details.append((*key, chosen or "-", len(cond.pairs), mass if not chosen else 0))
    check(controls >= {(624, 656), (588, 656)}, "missing common-ban tests")
    check(len(seen) == sum(map(len, cores.values())), "unused premise")
    for method, pool in rebuilt.items():
        check(cores[method] == [((i, j), a, b) for i, j, a, b in pool.rows], "changed proof registry")
    table(root / "d10-repack-cores.tsv", "method proofs reuse probes inspected_options recursion_or_deletion "
          "literals widest", (pool.export(root) for pool in rebuilt.values()))
    check(next(prices, None) is None and next(cases, None) is None, "foreign receipts")
    table(root / "d10-repack-panel.tsv", "box piece level numerator denominator strict pivots", examples)
    table(root / "closed.tsv", "box piece first_price pairs mass", details)
    rows = []
    left, live = total, len(data)
    for arm in LEVELS:
        left -= benefit[arm]
        live -= tally[arm]
        rows.append((arm, usage[arm], pivots[arm], tally[arm], live, f"{left/total:.12g}", left))
    table(root / "d10-repack-bank.tsv", "arm attempts pivots excluded survivors fraction_fixed47 mass", rows)
    check(left == sum(v[2] for v in remaining.values()), "lost domain")
    print("bank", tally, "open", len(remaining), "retained", left/total, flush=True)
    return remaining


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("run", type=Path)
    parser.add_argument("--data", type=Path, default=ARCHIVES)
    args = parser.parse_args()
    advance(Bank(args.data), args.run)


if __name__ == "__main__":
    main()
