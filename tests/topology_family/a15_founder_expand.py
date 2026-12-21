"""Expand only across co-displayed parent/child productions of exact minimizers.

python3 -B tests/topology_family/a15_founder_expand.py RESULTS_ROOT WORK
This is discovery on a restricted language. A failure to finish a round
has no implication for its optimum or the unrestricted d10 score.
"""

from argparse import ArgumentParser
from collections import Counter, defaultdict
from dataclasses import dataclass, field
from itertools import product
from pathlib import Path

from a15_founder import Experiment, check, parse, table, tags
from a15_founder_grammar import add, expand, literal
from a15_founder_native import read


@dataclass(slots=True, eq=False)
class State:
    mask: int
    profile: int
    cost: int
    count: int
    splits: list = field(default_factory=list)


def price(e, rules, meter, limit):
    states = {m: [State(m, x.profile, 0, 1)] for m, x in e.tips.items()}
    for c in sorted(rules):
        rows = {}
        for a, b in sorted(rules[c]):
            check(0 < a < b < c and a & b == 0 and a | b == c, "malformed grammar")
            width = len(states[a]) * len(states[b])
            if meter["joins"] + width > limit:
                return None, []
            meter["joins"] += width
            for u, v in product(states[a], states[b]):
                profile, delta = e.fitch.join(u.profile, v.profile)
                cost = u.cost + v.cost + delta
                r = rows.get(profile)
                if r is None or cost < r.cost:
                    rows[profile] = State(c, profile, cost, u.count * v.count, [(u, v)])
                elif cost == r.cost:
                    r.count += u.count * v.count
                    r.splits.append((u, v))
        # For a fixed exterior assignment the advantage of a costlier row
        # can be at most one per site with an extra supported state. If
        # strictly dominated, it cannot occur even in a tied optimum.
        cheapest = min(rows.values(), key=lambda r: r.cost)
        kept = []
        for r in rows.values():
            if r.cost > cheapest.cost:
                extra = r.profile & ~cheapest.profile
                missing = (e.fitch.ones ^ e.fitch.empty(extra)).bit_count()
                if cheapest.cost + missing < r.cost:
                    meter["dominated"] += 1
                    continue
            kept.append(r)
        states[c] = kept
        meter["peak"] = max(meter["peak"], len(kept))
    total = {r: r.cost + e.fitch.join(r.profile, e.fitch.leaves[0])[1] for r in states[e.full]}
    best = min(total.values())
    return best, [r for r in total if total[r] == best]


def extract(roots):
    live = []
    ids = {}

    def visit(r):
        if r not in ids:
            for a, b in r.splits:
                visit(a)
                visit(b)
            ids[r] = len(live)
            live.append(r)
        return ids[r]

    for r in roots:
        visit(r)
    return live, ids


def write_check(e, out, name, live, ids, best, count):
    """Serialize a bottom-up unambiguous grammar. Recount each row,
    reconstruct its response on every production and include the UA."""
    path = out / (name + ".tsv")
    table(path, "state mask named_count children",
          ([ids[r], f"{r.mask:x}", r.count, ",".join(f"{ids[a]}/{ids[b]}" for a, b in r.splits) or "-"]
           for r in live))
    seen, index = set(), []
    total = 0
    for i, row in enumerate(read(path)):
        mask = int(row["mask"], 16)
        check(i == int(row["state"]), "indices")
        if row["children"] == "-":
            info = e.tips[mask].profile, 0
            ways = 1
        else:
            info, ways = None, 0
            codes = row["children"].split(",")
            check(len(set(codes)) == len(codes), "duplicate production")
            for code in codes:
                x, y = map(int, code.split("/"))
                check(0 <= x < i and 0 <= y < i, "cycle")
                left, p, a, u = index[x]
                right, q, b, v = index[y]
                check(left < right and not left & right and left | right == mask, "child coverage")
                profile, delta = e.fitch.join(p, q)
                value = profile, a + b + delta
                check(info is None or value == info, "wrong response")
                info, ways = value, ways + u * v
        check((mask, info) not in seen and ways == int(row["named_count"]), "state or count")
        seen.add((mask, info))
        index.append((mask, *info, ways))
        if mask == e.full:
            p, cost = info
            check(cost + e.fitch.join(p, e.fitch.leaves[0])[1] == best, "reference cost")
            total += ways
    check(total == count, "named optimum count")


def nominations(live):
    """Follow actual tied backpointers. Never assume that compatible clade
    names imply two parent/child choices have a common optimum."""
    choices = set()
    for r in live:
        for a, b in r.splits:
            for c, s in ((a, b), (b, a)):
                for x, y in c.splits:
                    choices.add((r.mask, x.mask, y.mask, s.mask))
    return choices


def main(source, out, rounds):
    e = Experiment(source)
    controls = {r["panel"]: r for r in read(out / "grammar.tsv")}
    neutral = defaultdict(set)
    anchor = defaultdict(set)
    rules = defaultdict(set)
    for row in read(out / "starts.tsv"):
        base = literal(e.read(parse(row["clades"])))
        options = read(out / "menus" / (row["start"] + ".tsv"))
        for c, splits in expand(base, options).items():
            rules[c].update(splits)
            if row["radius"] == "anchor":
                anchor[c].update(splits)
        if row["radius"] == "anchor":
            for c, splits in expand(base, [r for r in options if r["score"] == "629"]).items():
                neutral[c].update(splits)
    ledger = []
    samples = []
    last = []
    folder = out / "expanded"
    folder.mkdir(exist_ok=True)
    for step in range(-1, rounds + 1):
        pool = anchor if step < 0 else rules
        label = "seven-all" if step < 0 else ("all-starts-NNI" if step == 0 else f"wave-{step}")
        work = Counter()
        best, roots = price(e, pool, work, 20000000 if step == 1 else 2500000)
        prefix = [label, len(pool), sum(map(len, pool.values())), work["joins"], work["peak"],
                  work["dominated"]]
        if best is None:
            ledger.append(prefix + ["-"] * 8)
            break
        count = sum(r.count for r in roots)
        if label in controls:
            check(best == int(controls[label]["best"]) and count == int(controls[label]["optimum"]),
                  "unfiltered control mismatch")
        if last and step > 0:
            check(best < last[0] or best == last[0] and count >= last[1], "lost accepted trees")
        last = best, count
        live, ids = extract(roots)
        write_check(e, folder, label, live, ids, best, count)
        # One witness using as many non-neutral splits as possible.
        examples = {}
        for r in live:
            examples[r] = max(((examples[a][0] + examples[b][0] +
                                int((a.mask, b.mask) not in neutral.get(r.mask, ())),
                                examples[a][1] + examples[b][1] + (r.mask,))
                               for a, b in r.splits), default=(0, ()))
        novel, tree = max(examples[r] for r in roots)
        tree = frozenset(tree[:-1])
        e.verify({best: [tree]})
        samples.append([label, best, novel, tags(tree)])
        choices = nominations(live)
        splits = sum(len(r.splits) for r in live)
        before = sum(map(len, pool.values()))
        if step >= 0 and step < rounds:
            for p, a, b, s in sorted(choices):
                for x, y in ((a, b), (b, a)):
                    add(pool, x | s, x, s)
                    add(pool, p, x | s, y)
        added = sum(map(len, pool.values())) - before
        ledger.append(prefix + [best, count, len(live), splits, len(choices), added, novel, len(roots)])
        print(*ledger[-1], flush=True)
        if step >= 0 and not added:
            break
    table(out / "expansion.tsv", "panel parents splits joins peak dominated best optimum live_states "
          "live_rules contacts added novel roots", ledger)
    table(out / "expanded-witness.tsv", "panel score novel clades", samples)


if __name__ == "__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("source", type=Path)
    p.add_argument("out", type=Path)
    p.add_argument("--rounds", default=3, type=int)
    args = p.parse_args()
    main(args.source, args.out, args.rounds)
