"""Small nonnegative, conflict, parity and directed cyclic cuts on d10 stalls."""
import argparse
from collections import Counter
from functools import lru_cache
from itertools import combinations
from math import gcd
from pathlib import Path

from a19_repack import ARCHIVES, check, crosses, records, table
from a19_repack_rows import Bank, CAP, Conditions, terms, canonical, parse_terms
from a19_repack_check import verify
from a19_repack_branch import survivors


MODES = ("conflict", "parity", "round", "cyclic")
BATCH = 24


def derive(cond, kind, prime, use):
    """Integer cut on e >= lower, explicitly retaining every row slack."""
    rows = cond.bank.rows
    check(use and all(0 <= j < len(rows) for j in use), "foreign ingredient")
    check(prime in ((2,) if kind in ("conflict", "parity") else (3, 5, 7)), "wrong divisor")
    check(all(0 < v < prime for v in use.values()), "invalid positive multiplier")
    lower = cond.paid
    body, rhs = Counter(), 0
    grid = []
    for j, v in use.items():
        a, b = rows[j]
        b += int(j in cond.raised)
        check(b > 0, "inactive cut ingredient")
        for i, c in a:
            body[i] += c*v
        rhs += b*v
        grid.append((a, b))
    if kind == "conflict":
        # At most one of three integer variables equals its lower bound.
        check(len(grid) == 3 and len(body) == 3 and set(body.values()) == {2}, "not a triangle")
        for a, b in grid:
            check(len(a) == 2 and all(c == 1 for i, c in a) and
                  b > sum(lower.get(i, 0) for i, c in a), "not an edge")
        return canonical({i: 1 for i in body}), 2 + sum(lower.get(i, 0) for i in body)
    reduced = rhs-sum(v*lower.get(i, 0) for i, v in body.items())
    r = reduced % prime
    check(r != 0, "integral aggregate")
    if kind in ("parity", "round"):
        coef = {i: -(-v // prime) for i, v in body.items()}
        return canonical(coef), -(-reduced // prime) + sum(v*lower.get(i, 0) for i, v in coef.items())
    check(kind == "cyclic", "unknown cut family")

    def directed(x):
        return min((x % prime)*(prime-r), ((-x) % prime)*r)

    coef = Counter({i: directed(v) for i, v in body.items()})
    bound = r*(prime-r)+sum(v*lower.get(i, 0) for i, v in coef.items())
    for j, v in use.items():
        a, b = rows[j]
        k = directed(-v)
        bound += k*(b + int(j in cond.raised))
        for i, c in a:
            coef[i] += k*c
    d = gcd(bound, *coef.values())
    return canonical({i: v//d for i, v in coef.items() if v}), bound//d


def select(cond, x):
    """Nominate cuts only. A float affects the order, never their validity."""
    edges, tight, duplicate = {}, [], set()
    lower = cond.paid
    live = {i for i in x if x[i] - lower.get(i, 0) > 1e-6}
    for j, (a, b) in enumerate(cond.bank.rows):
        b += int(j in cond.raised)
        if b <= 0:
            continue
        r = b-sum(c*lower.get(i, 0) for i, c in a)
        if r <= 0:
            continue
        if len(a) == 2 and a[0][1] == a[1][1] == 1:
            edges.setdefault((a[0][0], a[1][0]), j)
        if abs(sum(x[i]*c for i, c in a)-b) > 1e-6:
            continue
        compact = tuple((i, c) for i, c in a if i in live)
        if compact and compact not in duplicate:
            duplicate.add(compact)
            tight.append((len(compact), j, compact, r))
    bids = {mode: {} for mode in MODES}

    def offer(mode, d, use):
        cut = derive(cond, mode, d, use)
        a, b = cut
        gain = b-sum(c*x[i] for i, c in a)
        if gain > 1e-7:
            merit = gain / max(1, sum(c for i, c in a if i not in cond.perfect))
            bids[mode].setdefault(cut, (-merit, len(use), d, terms(use)))

    small = sorted(i for i in live if x[i]-lower.get(i, 0) < .999999)
    for i, j, k in combinations(small, 3):
        triple = (i, j), (i, k), (j, k)
        if all(e in edges for e in triple):
            offer("conflict", 2, {edges[e]: 1 for e in triple})

    def add(a, b, weight):
        for i, c in b.items():
            n = (a.get(i, 0)+weight*c) % d
            if n:
                a[i] = n
            else:
                a.pop(i, None)

    tight.sort()
    for d in (2, 3, 5, 7):
        basis = {}
        for _, j, projected, rhs in tight:
            s = {i: c % d for i, c in projected if c % d}
            use = {j: 1}
            while s:
                i = min(s)
                if i not in basis:
                    basis[i] = s, rhs, use
                    break
                row, b, multipliers = basis[i]
                factor = -s[i]*pow(row[i], -1, d)
                add(s, row, factor)
                add(use, multipliers, factor)
                rhs = (rhs+factor*b) % d
            if not s and rhs % d:
                if d == 2:
                    offer("parity", d, use)
                else:
                    offer("round", d, use)
                    offer("cyclic", d, use)
    return {m: sorted(by.values())[:BATCH] for m, by in bids.items()}


def triples(cond):
    """Find failures of joint realization after every pair passes."""
    bank = cond.bank
    live = {i: [o for o in bank.proof.single[i] if not o & cond.ban and
                not any(crosses(u, v) for u in o for v in cond.need)] for i in bank.multi}
    sites = [i for i in sorted(live) if live[i]]

    @lru_cache(None)
    def compatible(a, b):
        return all(not crosses(x, y) for x in a for y in b)

    allowed = {(i, j) for i, j in combinations(sites, 2)
               if any(compatible(a, b) for a in live[i] for b in live[j])}
    tested, failed = 0, []
    for i, j, k in combinations(sites, 3):
        if (i, j) in allowed and (i, k) in allowed and (j, k) in allowed:
            tested += 1
            if not any(compatible(a, b) and compatible(a, c) and compatible(b, c)
                       for a in live[i] for b in live[j] for c in live[k]):
                failed.append(f"{i}/{j}/{k}")
    return tested, ",".join(failed) or "-"


def driver(bank, root, fit):
    panel = {(i, j): v for (i, j, path), v in survivors(bank, root).items()}
    candidates, results, threes = [], [], []
    if not fit:
        prices = records(root / "cut-prices.tsv")
        available = records(root / "cuts.tsv")
    counts, closed, pivots, saved = (Counter() for _ in range(4))
    for step, (key, (need, ban, mass, _)) in enumerate(panel.items()):
        cond = Conditions(bank, need, ban)
        cond.strengthen()
        threes.append((*key, *triples(cond)))
        if fit:
            fit.fit(cond)
            bids = select(cond, fit.point)
        for mode in MODES:
            choices = []
            if fit:
                for _, _, d, offer in bids[mode]:
                    candidates.append((*key, mode, d, offer))
                    choices.append((d, offer))
            else:
                receipt = next(prices)
                check((str(key[0]), str(key[1]), mode) == (receipt["box"], receipt["piece"], receipt["arm"]),
                      "misaddressed stall")
                num_cuts = int(receipt["cuts"])
                check(0 <= num_cuts <= BATCH, "unbounded cut request")
                for _ in range(num_cuts):
                    r = next(available)
                    check(all(r[t] == receipt[t] for t in ("box", "piece", "arm")), "wrong cut")
                    choices.append((int(r["prime"]), r["multipliers"]))
            cuts = [derive(cond, mode, d, parse_terms(text)) for d, text in choices]
            if fit:
                if cuts:
                    fit.add(cuts)
                num, den, weights = fit.fit(cond)
                results.append((*key, mode, len(cuts), num, den, int(num > CAP*den), fit.moves, terms(weights)))
                if cuts:
                    check(fit.h.deleteRows(len(cuts), list(range(fit.size, len(fit.rows)))) == fit.ok, "LP reset")
                    del fit.rows[fit.size:]
            else:
                decision = verify(bank, cond, receipt, len(bank.rows), cuts)
                if decision:
                    saved[key] = mass
                counts[mode] += len(cuts)
                closed[mode] += decision
                pivots[mode] += int(receipt["pivots"])
        if step % 10 == 0:
            print("stalls", step, len(results), len(candidates), flush=True)
    if fit:
        table(root / "cuts.tsv", "box piece arm prime multipliers", candidates)
        table(root / "cut-prices.tsv", "box piece arm cuts numerator denominator strict pivots packing", results)
    else:
        check(next(prices, None) is None and next(available, None) is None, "foreign stall receipt")
        table(root / "triples.tsv", "box piece trials impossible", threes)
        table(root / "d10-repack-cuts.tsv", "mode domains cuts strict pivots",
              ((k, len(panel), counts[k], closed[k], pivots[k]) for k in MODES))
        print("cuts", counts, closed, "union", len(saved), "triples", sum(r[2] for r in threes), flush=True)
    return saved


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("run", type=Path)
    parser.add_argument("--data", type=Path, default=ARCHIVES)
    parser.add_argument("--verify", action="store_true")
    args = parser.parse_args()
    bank = Bank(args.data)
    if args.verify:
        solver = None
    else:
        from a19_repack_fit import Fit
        solver = Fit(bank, "trees")
    driver(bank, args.run, solver)
