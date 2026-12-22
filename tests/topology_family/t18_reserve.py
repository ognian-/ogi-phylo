"""Second, separate T18 test. Reserve a minimum-cost witness in the split budget."""

import argparse
from collections import Counter, defaultdict
from itertools import product
from math import log2
from pathlib import Path
from random import Random

from a15_founder import check, parse, table
from a15_temporal import rows
from t17_memory import archived_tree
from t17_retention import digest, solve
from t18_policy import CAP, encode, packets, price, read_group, usage
from t18_walk import Alignment, CLOCK, HEADER, line, walk

PANELS = ("past12", "past6", "past0", "d2", "d5", "d6", "d10")
GROUPS = 5
K = 16
ARMS = ("uniform", "support", "direct", "history", "reserve", "reserve_support",
        "reserve_direct", "reserve_history")


def minimum(e, active, available, k):
    """Pareto chart for price and new productions used by ONE derivation.

    Each span occurs once per tree, so subtrees cannot share a charged
    production. Within one Fitch response lower price and no more charges
    is a valid substitution. Keep one witness per nondominated point.
    """
    cells = {m: {x.profile: {0: (0, frozenset())}} for m, x in e.tips.items()}
    rights = defaultdict(list)
    for r in sorted(active | available):
        rights[r[0]].append(r)
    work = 0
    for m, alternatives in sorted(rights.items()):
        bucket = defaultdict(dict)
        for r in alternatives:
            a, b = r[1]
            extra = frozenset([r]) if r not in active else frozenset()
            for (p, left), (q, right) in product(cells[a].items(), cells[b].items()):
                z, delta = e.fitch.join(p, q)
                dest = bucket[z]
                for (u, (x, lx)), (v, (y, ly)) in product(left.items(), right.items()):
                    work += 1
                    size = u+v+len(extra)
                    if size <= k and (size not in dest or x+y+delta < dest[size][0]):
                        dest[size] = (x+y+delta, lx | ly | extra)
        keep = cells[m] = {}
        for profile, costs in bucket.items():
            low = float("inf")
            for size, (cost, chosen) in sorted(costs.items()):
                if cost < low:
                    check(len(chosen) == size, "charged a split twice")
                    keep.setdefault(profile, {})[size] = cost, chosen
                    low = cost
    winners = [(c+e.fitch.join(z, e.fitch.leaves[0])[1], u, z, s)
               for z, costs in cells[e.full].items() for u, (c, s) in costs.items()]
    best, used, _, selected = min(winners)
    check(price(e, active | selected)[0] == best and work <= CAP, "infeasible reserve")
    return best, used, selected, work


def starts(root, founder, e, panel):
    if panel.startswith("d"):
        return [e.resolve(f"T18b:{panel}:{35601+i}") for i in range(GROUPS*6)]
    data = defaultdict(list)
    for r in rows(founder/"parent-history.tsv"):
        if r["phase"] == "tbr" and r["lineage"].endswith("-de-novo"):
            data[r["lineage"]].append(r)
    check(len(data) == GROUPS*6, "wrong T18 cohort")
    lag = int(panel[4:])
    result = []
    for _, track in sorted(data.items()):
        row = track[-2-lag]
        tree = e.read(parse(row["clades"]))
        check(e.score(tree) == int(row["score"]) and tree.key.hex() == row["key"], "bad donor")
        result.append(tree)
    return result


def decide(e, frames, tag):
    current = [frozenset.union(*f[:3]) for f in frames]
    active = current[-1]
    present = {m for m, _ in active} | e.tips.keys()
    available = frozenset.union(*(tree for f in frames for tree in f))-active
    sampled = [0, CLOCK//2, CLOCK]
    supports, options, work = Counter(), set(), 0
    for i, f in enumerate(frames):
        entire = solve(e, frozenset.union(*f))
        work += entire.joins
        for split, count in usage(entire)[0].items():
            supports[split] += count/entire.count
        witness = archived_tree(e, entire, active, True)[1]
        for tree in f+[witness]:
            for parts, _ in packets(tree, active, present):
                if len(parts) <= K:
                    options.add(tuple(sorted(parts)))
    target, used, reserve, charge = minimum(e, active, available, K)
    work += charge
    fallback = sorted(available)
    Random(tag+":eligible").shuffle(fallback)
    ranked = sorted(fallback, key=lambda x: -round(supports[x], 11))
    offers = sorted(options)
    Random(tag+":panel").shuffle(offers)
    offers = [frozenset(t) for t in offers[:48]]
    rankings = {}
    for protected, seed in [(False, frozenset()), (True, reserve)]:
        menus = [current[t] | seed for t in sampled]
        bases = [price(e, menu) for menu in menus]
        work += sum(b[2] for b in bases)
        direct, history = [], []
        for bundle in offers:
            values = []
            for menu, (v, n, _) in zip(menus, bases, strict=True):
                x, y, cost = price(e, menu | bundle)
                work += cost
                values.append((1024*(v-x)+log2(y)-log2(n))/max(1, len(bundle-seed)))
            direct.append(values[-1])
            history.append(sum(values)/len(values))
        for kind, scores in [("direct", direct), ("history", history)]:
            rankings[protected, kind] = sorted(range(len(scores)), key=lambda i: -round(scores[i], 11))
    for arm in ARMS:
        protected = arm.startswith("reserve")
        kind = arm.removeprefix("reserve_")
        chosen = set(reserve) if protected else set()
        for i in rankings.get((protected, kind), ()):
            if len(chosen | offers[i]) <= K:
                chosen.update(offers[i])
        for r in ranked if kind == "support" else fallback:
            if len(chosen) == K:
                break
            chosen.add(r)
        check(chosen <= available and len(chosen) == K, "wrong byte budget")
        x, y, diagnostic = price(e, active | chosen)
        check(x >= target and (not protected or x == target), "wrong budgeted optimum")
        yield [arm, target, used, charge, len(offers), work, x, y, diagnostic, encode(e, chosen).hex()]


def bind(out, verify=True):
    here = Path(__file__).parent
    files = [here/x for x in ("t18_reserve.py", "t18_reserve.txt", "t18_walk.py", "t18_policy.py",
                              "t17_memory.py", "t17_retention.py", "a15_founder.py")]
    files += [out/"prefix.tsv", out/"choices.tsv"]
    checks = [(f.name, digest(f)) for f in files]
    if verify:
        check([(r["file"], r["sha256"]) for r in rows(out/"lock.tsv")] == checks, "modified reserve lock")
    else:
        table(out/"lock.tsv", "file sha256", checks)


def freeze(root, founder, out):
    out.mkdir()
    data = []
    for panel in PANELS:
        e = Alignment(root, panel)
        for i, tree in enumerate(starts(root, founder, e, panel)):
            g, d = divmod(i, 6)
            data.append(line(panel, g, d, 0, e.score(tree), 0, (0, 0), tree))
            data.extend(walk(e, panel, g, d, tree, {tree.key}, 1, CLOCK))
    table(out/"prefix.tsv", HEADER, data)
    data = rows(out/"prefix.tsv")
    choices = []
    for panel in PANELS:
        e = Alignment(root, panel)
        for g in range(GROUPS):
            f = read_group(e, [r for r in data if r["panel"] == panel and int(r["group"]) == g])
            for entry in decide(e, f, f"T18b-{panel}-{g}"):
                choices.append([panel, g, *entry])
        print(panel, len(choices), flush=True)
    table(out/"choices.tsv", "panel group arm target reserved pareto proposed work now now_count check payload", choices)
    bind(out, False)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    for name in ("source", "founder", "out"):
        cli.add_argument(name, type=Path)
    args = cli.parse_args()
    freeze(args.source, args.founder, args.out)
