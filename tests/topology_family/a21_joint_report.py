#!/usr/bin/env python3
"""Replay the A20 reference, raise earlier score requirements, then cover by credit."""
import argparse
from collections import Counter
import csv
from itertools import product
import json
from pathlib import Path
from math import prod

from a15_d2_report import table
from a18_d2 import histogram
from a21_d2_prices import quote
from a21_joint import check, joint as signed_joint, trees
from a21_joint_run import sources

PUB = Path(__file__).resolve().parents[2]/"publication"
A20 = PUB/"A20-B20"


def records(path):
    with path.open() as stream:
        return list(csv.DictReader(stream, delimiter="\t"))


def penalty(i):
    return max(0, i-2)


def matrix_cover(rows, cols, cells, h, height):
    """Cover remaining feasible edges by minimum capacity rows and columns."""
    k = len(rows)
    r = list(rows)
    s = list(cols)
    fixed = 0
    for (i, j), v in cells.items():
        check(1 <= i <= height and 1 <= j <= 3 and v >= 0, "invalid fixed cell")
        r[i-1] -= v
        s[j-1] -= v
        if penalty(i)+penalty(j) < h:
            fixed += v
    check(min(r+s) >= 0, "negative remaining marginal")
    edges = [sum(1 << j for j in range(k) if penalty(i+1)+penalty(j+1) < h
               and not (i < height and j < 3)) for i in range(k)]
    best = None
    for buy in range(1 << k):
        rhs = cost = 0
        for i, v in enumerate(r):
            if buy >> i & 1:
                cost += v
            else:
                rhs |= edges[i]
        cost += sum(v for j, v in enumerate(s) if rhs >> j & 1)
        key = fixed+cost, buy, rhs
        if best is None or key < best:
            best = key
    return best


def thresholds(prices, budget):
    best = {0: (0, ())}
    for values in prices:
        prev, best = best, {}
        for j in range(budget+1):
            best[j] = min((prev[j-t][0]+values[t], prev[j-t][1]+(t,))
                        for t in range(j+1) if j-t in prev)
    return best[budget]


def cover(marg, cells, slack, sizes, height):
    """Marginal costs for s=1..K with the final bin representing >=K."""
    pop = sum(marg[0])
    check(all(sum(r) == pop and min(r) >= 0 for r in marg), "inconsistent credit slice")
    k = len(marg[0])
    need = slack+1
    max_need = sum(sizes)*(k-2)+1
    # Above this cutoff even the least informative tail bin is affordable.
    if need >= max_need:
        return pop, pop, (), (), 0, 0
    costs = [[sum(v for j, v in enumerate(r, 1) if m*penalty(j) < h)
            for h in range(need+1)] for m, r in zip(sizes, marg)]
    direct, split = thresholds(costs, need)
    pairs = [matrix_cover(marg[0], marg[1], cells, h, height) for h in range(need+1)]
    coupled, policy = thresholds([[v for v, a, b in pairs], *costs[2:]], need)
    joint, a, b = pairs[policy[0]]
    check(0 <= coupled <= direct <= pop, "invalid paired bound")
    # Independent coverage test on the rectangular alphabet, including tails.
    for i, j in product(range(1, k+1), repeat=2):
        if penalty(i)+penalty(j) >= policy[0]:
            continue
        if i <= height and j <= 3:
            continue
        check(a >> (i-1) & 1 or b >> (j-1) & 1, "uncovered paired score")
    check(sum(split) == sum(policy) == need, "wrong cover threshold")
    return direct, coupled, split, policy, a, b


def earlier(data, b, base, pairs, refs, marg):
    """Use a high-first condition on the second A20 low branch, no other change."""
    plan = next(r for r in records(A20/"d2-once-winners.tsv") if r["box"] == b)
    high = list(map(int, plan["high_thresholds"]))
    check(plan["order"].startswith("12") and high[0] == 3
          and int(plan["upper"]) == int(refs["box"+b]), "changed A20 arm")
    old = {(int(r["stage"]), int(r["target"])): [int(r[t]) for t in ("one", "two", "three")]
         for r in records(data/"larch3-A20-B20.Y4qyDlQF/d2/d2-once.tsv")
         if r["box"] == b and int(r["stage"]) in (1, 2)}
    removed = 0
    for (stage, t), values in old.items():
        for j, n in enumerate(values, 1):
            threshold = t+penalty(j)
            def mass(i):
                return sum(v for (c, x, y), v in pairs.items()
                           if c >= threshold and x == i and y == j)
            solo = sum(v for (c, s), v in marg[stage-1].items() if c >= threshold and s == j)
            check(solo-(mass(1) if stage == 2 else 0) == n, "A20 singleton mismatch")
            if stage == 2 and t == base+1 and j < high[1]:
                removed += mass(2)
                check(mass(2) <= n, "oversubtracted paired branch")
    return removed


def reprice(data, b, base, sizes, pairs, marg, old):
    """Choose the prior order's thresholds again, charging both first marks."""
    name = next(r["order"] for r in records(A20/"d2-once-winners.tsv") if r["box"] == b)
    order = list(map(int, name))
    rows = {(int(r["stage"]), int(r["target"])): [int(r[t]) for t in ("tail", "one", "two", "three")]
          for r in records(data/"larch3-A20-B20.Y4qyDlQF/d2/d2-once.tsv") if r["box"] == b}
    check(len(rows) == {"3": 38, "5": 40}[b] and order[:2] == [1, 2], "changed A20 transfers")
    cap = base+6
    m1, m2 = [Counter(), Counter()]
    for m, tab in zip((m1, m2), marg):
        for (c, i), v in tab.items():
            m[min(cap, c), i] += v

    def first(h):
        value = 0
        for (c, i), v in m1.items():
            slack = c-base-penalty(i)
            if i >= h or slack < 0:
                continue
            if slack <= 1:
                value += sum(pairs[c, i, j] for j in range(1, 3+slack))
            else:
                value += v
        return value

    def second(h, k):
        value = 0
        for (c, j), v in m2.items():
            slack = c-base-penalty(j)
            if j >= k or slack < h-2:
                continue
            if slack <= 1:
                value += sum(pairs[c, i, j] for i in range(h, 3+slack))
            else:
                value += v-sum(pairs[c, i, j] for i in range(1, h))
        return value

    prior = []
    choices = []
    for policy in product((2, 3, 4), repeat=5):
        t = base
        bins = []
        for i, h in zip(order, policy):
            bins.append(sum(rows[i, t][1:h]))
            t += sizes[i-1]*(h-2)
        bins.append(rows[0, t][0])
        prior.append(sum(bins))
        left = first(policy[0])
        right = second(*policy[:2])
        check(0 <= left <= bins[0] and 0 <= right <= bins[1], "incorrect repricing")
        rest = sum(bins[2:])
        choices.append((left+right+rest, "".join(map(str, policy)), left, right, rest))
    check(min(prior) == old, "incorrect reference schedule")
    return min(choices)


def unconditional(row, stages, marg, pairs, total, height, width=3):
    """At z=1 every signed event correction vanishes. Check this by projection."""
    for stage, tab in zip(stages, marg):
        owner, x, y = stage["mark"]
        a, b = x.bit_count(), y.bit_count()
        scale, rem = divmod(total, trees(a+b-1))
        check(not rem, "nonuniform unmarked projections")
        for score in range(1, 5):
            n = sum(v for (c, i), v in tab.items() if score == i)
            check(n == scale*histogram(a, b, score), "unconditional score mismatch")
    n = len(dict(row["parts"])[owner])
    check(all(k["mark"][0] == owner for k in stages), "different mark owners")
    marks = [tuple(k["mark"][1:]) for k in stages[:2]]
    # Original exterior, irrespective of the selected credit outgroup.
    independent, _ = signed_joint((n, n, {}), marks, 0, height, width)
    scale = total//trees(n)
    for i, j in product(range(1, height+1), range(1, width+1)):
        mass = sum(v for (c, x, y), v in pairs.items() if (x, y) == (i, j))
        check(mass == scale*independent[0, i, j], "paired projection disagreement")


def corner(row, stages, marg, total, out, more):
    """Complete exactly the set p(i)+p(j) <= 2 on the leading two marks."""
    base = row["target"]
    reverse = Counter({(c, i, j): v for c, i, j, v in json.loads((out/"3-2-4.json").read_text())})
    check(all(0 <= c <= base+6 and 1 <= i <= 2 and 1 <= j <= 4 and v >= 0
              for (c, i, j), v in reverse.items()), "invalid complementary panel")
    check(Counter({k: v for k, v in reverse.items() if k[2] <= 3}) ==
          Counter({k: v for k, v in more.items() if k[1] <= 2}), "changed shared cells")
    unconditional(row, stages, marg, reverse, total, 2, 4)
    union = Counter(more)
    for (c, i, j), v in reverse.items():
        union[c, i, j] = v
    for axis, counts in enumerate(marg[:2], 1):
        for c, s in product(range(base+7), range(1, 6)):
            known = sum(v for k, v in union.items() if k[0] == c and k[axis] == s)
            available = sum(v for (u, t), v in counts.items() if min(u, base+6) == c and t == s)
            check(known <= available, "corner exceeds marginal")
    eligible = [(i, j) for i, j in product(range(1, 6), repeat=2) if penalty(i)+penalty(j) <= 2]
    check(all(i <= 4 and j <= 3 or i <= 2 and j <= 4 for i, j in eligible), "missing affordable cell")
    return sum(union[base+2, i, j] for i, j in eligible), union


def report(data, out, extend=False, complete=False):
    reference = next(r for r in records(A20/"d2-ablations.tsv") if r["arm"] == "once")
    assembly = []
    slices = []
    schedules = []
    for b, row, stages in sources(data):
        base = row["target"]
        sizes = [len(x["remove"]) for x in stages]
        pairs = Counter({(c, i, j): v for c, i, j, v in json.loads((out/f"{b}-3-3.json").read_text())})
        marg = [Counter({(c, s): v for c, s, v in group})
              for group in json.loads((out/f"{b}-scalar.json").read_text())]
        check(len(marg) == 5 and all(0 <= c <= base+6 and 1 <= i <= 3 and 1 <= j <= 3 and v >= 0
                                   for (c, i, j), v in pairs.items()), "incomplete panel")
        total = row["factor"]*prod(trees(len(ch)) for part, ch in row["parts"])
        check(all(sum(u.values()) == total and min(u.values()) >= 0 and
                  all(0 <= c <= len(row["probes"]) and 1 <= s <= 5 for c, s in u)
                  for u in marg), "incorrect marginal total")
        height = 4 if extend and b == "3" else 3
        more = pairs
        if height == 4:
            more = Counter({(c, i, j): v for c, i, j, v in json.loads((out/f"{b}-4-3.json").read_text())})
            check(all(0 <= c <= base+6 and 1 <= i <= height and 1 <= j <= 3 and v >= 0
                      for (c, i, j), v in more.items()), "invalid extended panel")
            check(pairs == Counter({k: v for k, v in more.items() if k[1] <= 3}), "changed interior cells")
        unconditional(row, stages, marg, more, total, height)
        limit = None
        if complete and b == "3":
            limit, union = corner(row, stages, marg, total, out, more)
        # Check both projections of every pair slice, including the pooled tail.
        for c in range(base+7):
            fixed = {(i, j): v for (u, i, j), v in more.items() if u == c}
            matrix_cover(*[[sum(v for (u, t), v in r.items() if min(u, base+6) == c and t == s)
                            for s in range(1, 6)] for r in marg[:2]], fixed, 0, height)
        removed = earlier(data, b, base, pairs, reference, marg)
        old = int(reference["box"+b])
        revised, policy, left, right, rest = reprice(data, b, base, sizes, pairs, marg, old)
        schedules.append([b, policy, left, right, rest, revised])
        check(revised <= old-removed, "weaker repricing")
        direct = joint = lifted = tariff = strongest = 0
        for c in range(len(row["probes"])+1):
            rows = [[tab[c, s] for s in range(1, 6)] for tab in marg]
            pop = sum(rows[0])
            check(all(sum(r) == pop for r in rows), "different scalar populations")
            if not pop or c < base:
                continue
            fixed = {(i, j): v for (u, i, j), v in pairs.items() if u == c and u < base+6}
            d, j, split, policy, a, r = cover(rows, fixed, c-base, sizes, 3 if c < base+6 else 0)
            if height == 4 and c < base+6:
                fixed = {(i, y): v for (u, i, y), v in more.items() if u == c}
                _, high, _, policy, a, r = cover(rows, fixed, c-base, sizes, height)
                check(high <= j, "extension regressed")
            else:
                high = j
            paid, prices = quote(rows, fixed, c-base, sizes, height if c < base+6 else 0)
            check(0 <= paid <= high, "incorrect fractional prices")
            piece, last_prices = paid, "-"
            if limit is not None and c < base+6:
                final = {(i, y): v for (u, i, y), v in union.items() if u == c}
                piece, last_prices = quote(rows, final, c-base, sizes, height, width4=2)
                check(0 <= piece <= paid, "incorrect corner prices")
                if c == base+2:
                    check(piece <= limit, "corner price exceeds exact pair histogram")
            strongest += piece
            tariff += paid
            lifted += high
            direct += d
            joint += j
            encode = lambda t: ",".join(map(str, t)) or "-"
            slices.append([b, c, pop, d, j, high, paid, piece, encode(split), encode(policy), a, r, prices, last_prices])
        check(0 < removed < old and 0 < joint <= direct, "no joint gain")
        assembly.append([b, old, old-removed, revised, direct, joint, lifted, tariff, min(strongest, revised)])
        print("bound", b, "first", removed/old, "direct", direct/old, "joint", joint/old,
              "increment", direct-joint, flush=True)
    fixed = int(reference["all97"])-sum(r[1] for r in assembly)
    prior = {int(r["box"]): int(r["upper"]) for r in records(A20/"d2-cover.tsv")}
    check(len(prior) == 97 and 99 in prior and fixed == sum(n for k, n in prior.items() if k not in (3, 5)),
          "inconsistent previous assembly")
    assembly.append(["all97", *(fixed+sum(row[k] for row in assembly) for k in range(1, 9))])
    print("new all97", assembly[-1][-1], flush=True)
    table(out/"joint-upper.tsv", "box once prior_high repriced direct joint extended fractional best", assembly)
    table(out/"joint-plans.tsv", "box thresholds first second remaining upper", schedules)
    table(out/"joint-covers.tsv", "box credit population direct joint extended fractional best "
          "split policy rows cols prices corner_prices", slices)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("data", type=Path)
    p.add_argument("out", type=Path)
    p.add_argument("--extend", action="store_true")
    p.add_argument("--complete", action="store_true")
    args = p.parse_args()
    report(args.data, args.out, args.extend or args.complete, args.complete)
