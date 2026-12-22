"""Grade sealed donor sets. Exhaustive prices and truth tables are labels only."""

import argparse
from collections import Counter, defaultdict
from functools import lru_cache
from pathlib import Path
from statistics import fmean

import t17_retention as model
from a15_founder import Experiment, check, table
from a15_founder_grammar import chart
from a15_temporal import rows
from t16_owners import feasible


def restricted_count(pool, allowed):
    # For equal reference prices and fully repriced menus the intersection
    # consists of the winners using only splits in the other menu.
    counts = {}
    for key in sorted(pool.rules):
        links = pool.rules[key]
        counts[key] = (sum(counts[x]*counts[y] for x, y in links
                           if (key[0], (x[0], y[0])) in allowed) if links else 1)
    root = max(x[0] for x in pool.rules)
    return sum(counts[k] for k in counts if k[0] == root)


def report(entries, out):
    metrics = "cases distinct changed matched hit strict regret gap volume exclusive lost hits2".split()
    results = defaultdict(list)
    for row in entries:
        group, time, h, k, arm = row[:5]
        for name in ("all", group):
            results[name, h, k, arm].append(row[-len(metrics):])
    summary = []
    for key, records in results.items():
        vals = [sum(v) for v in zip(*records, strict=True)]
        for col in ("volume", "exclusive", "lost"):
            vals[metrics.index(col)] /= len(records)
        summary.append([*key, *(float(format(v, ".12g")) if isinstance(v, float) else v for v in vals)])
    table(out/"summary.tsv", "group horizon budget arm " + " ".join(metrics), summary)
    table(out/"decisions.tsv", "group step horizon budget arm mask chosen target oracle full full_count count "
          "intersection " + " ".join(metrics), entries)


def grade(e, source, out, first, groups):
    inputs = [Path(model.__file__), out/"observed.tsv", out/"paid.tsv", out/"forecasts.tsv"]
    check([(f.name, model.digest(f)) for f in inputs] ==
          [(r["file"], r["sha256"]) for r in rows(out/"lock.tsv")], "modified sealed decision")
    forecasts = {(int(r["group"]), int(r["step"]), int(r["budget"]), r["arm"]): r
                 for r in rows(out/"forecasts.tsv")}
    check(len(forecasts) == groups*len(model.TIMES)*3*len(model.ARMS), "wrong policy panel")
    paid = {(int(r["group"]), int(r["step"]), int(r["mask"])): r for r in rows(out/"paid.tsv")}
    check(len(paid) == groups*17*19, "wrong measurement budget")
    observed = {(int(r["group"]), int(r["step"]), int(r["donor"])): r["key"]
                for r in rows(out/"observed.tsv")}
    owners, charts, decisions = [], [], []
    for g, group in enumerate(model.panels(source, first, groups)):
        last = max(map(len, group))-1
        check(last > max(model.TIMES), "already stopped")
        for t in range(17):
            trees, singles = model.frame(e, group, t)
            for i, track in enumerate(group):
                check(observed[g, t, i] == track[min(t,len(track)-1)]["key"], "switched donor")
            for p in model.PAIRS + model.TRIPLES[4*(t%5):4*(t%5)+4]:
                r = paid[g, t, model.bitset(p)]
                rules = defaultdict(set)
                for m, ab in model.union(trees, p):
                    rules[m].add(ab)
                score, count, _, _, work, _ = chart(e, rules)
                check((score, count, work) == tuple(int(r[q]) for q in ("price", "count", "joins")),
                      "paid chart disagreement")
        requests = defaultdict(list)
        for t in model.TIMES:
            for h in (4, 12, "end"):
                target = last if h == "end" else min(last, t+h)
                requests[target].append((t, h))
        for target in sorted(requests):
            trees, singles = model.frame(e, group, target)
            best, valid = feasible(e, [dict(t) for t in trees])
            minimal = [s for s in sorted(valid) if all(u & s != u for u in valid if u != s)]
            needed = 63
            for mask in minimal:
                needed &= mask
            values = {}
            menus = {}
            for mask in range(1, 64):
                menus[mask] = model.union(trees, model.members(mask))
                rules = defaultdict(set)
                for m, ab in menus[mask]:
                    rules[m].add(ab)
                price, n, witness, _, joins, _ = chart(e, rules)
                check(price is not None and price >= best and (price == best) == (mask in valid)
                      and e.score(e.read(witness)) == price, "invalid target")
                values[mask] = price, n
                charts.append([g, target, mask, price, n, joins])
            owners.append([g, target, len(requests[target]), min(singles), best, values[63][1],
                           len(valid), len(minimal), min(m.bit_count() for m in minimal),
                           ",".join(map(str, minimal)), needed])

            @lru_cache(maxsize=64)
            def get(mask):
                x = model.solve(e, menus[mask])
                check((x.price, x.count) == values[mask], "wrong intersection chart")
                return x

            @lru_cache(maxsize=4096)
            def overlap(left, right):
                if values[left][0] != values[right][0]:
                    return 0
                if left == right:
                    return values[left][1]
                x = restricted_count(get(left), menus[right])
                check(x == restricted_count(get(right), menus[left]), "asymmetric intersection")
                return x

            for t, h in requests[target]:
                for k in (2, 3, 4):
                    masks = [s for s in values if s.bit_count() == k]
                    oracle = min(values[s][0] for s in masks)
                    baseline = int(forecasts[g, t, k, "price"]["keep"])
                    full = values[63][1]

                    def metric(s):
                        score, n = values[s]
                        common = overlap(s, baseline)
                        fraction = n/full if score == best else 0
                        return [int(s != baseline), int(score == oracle), int(score == best),
                                int(score < min(singles)), score-oracle, score-best,
                                fraction, (n-common)/full if score == best else 0, 1-fraction]

                    for arm in model.ARMS:
                        r = forecasts[g, t, k, arm]
                        rank = list(map(int, r["ranking"].split(",")))
                        mask = int(r["keep"])
                        check(mask == rank[0] and sorted(rank) == masks, "invalid prediction")
                        decisions.append([g, t, h, k, arm, mask, values[mask][0], target,
                                          oracle, best, full, values[mask][1], overlap(mask, baseline), 1,
                                          int(int(r["distinct"]) > 1), *metric(mask),
                                          int(any(s in valid for s in rank[:2]))])
                    random = [fmean(c) for c in zip(*(metric(s) for s in masks), strict=True)]
                    n, wins = len(masks), sum(s in valid for s in masks)
                    decisions.append([g, t, h, k, "random", "-", fmean(values[s][0] for s in masks),
                                      target, oracle, best, full, "-", "-", 1, 0, *random,
                                      1-(n-wins)*(n-wins-1)/(n*(n-1))])
            get.cache_clear()
            overlap.cache_clear()
        print("verified group", g, "through step", last, flush=True)
    table(out/"owners.tsv", "group target uses parent best trees feasible minimal size masks mandatory", owners)
    table(out/"subsets.tsv", "group target mask score count joins", charts)
    report(decisions, out)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    for name in ("source", "founders", "out"):
        cli.add_argument(name, type=Path)
    cli.add_argument("--first", type=int, default=33101)
    cli.add_argument("--groups", type=int, default=3)
    args = cli.parse_args()
    grade(Experiment(args.source), args.founders/"parent-history.tsv", args.out, args.first, args.groups)
