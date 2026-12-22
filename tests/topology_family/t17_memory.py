"""Freeze a one-tree archive while continuing three of the six searches.

The active sets come from t17_retention.py, using only observations to date.
No outcome file is read. Every stored tree is either an observed parent or
a minimizing derivation inside an observed pair or triple.
"""

from argparse import ArgumentParser
from collections import defaultdict
from functools import lru_cache
from pathlib import Path
from statistics import fmean

import t17_retention as model
from a15_founder import Experiment, check, table
from a15_temporal import rows

ACTIONS = ("price", "transport")
MEMORY = ("none", "dropped", "different", "winner", "recent", "classes", "diffusion",
          "contacts", "live", "all")


def encode(menu):
    return ",".join(f"{a:x}/{b:x}" for m, (a, b) in sorted(menu)) or "-"


def decode(text):
    pairs = [tuple(int(z, 16) for z in v.split("/")) for v in text.split(",")] if text != "-" else []
    return frozenset((a | b, (a, b)) for a, b in pairs)


def archived_tree(e, accepted, active, novel):
    """Choose one witness among exact ties in a paid response chart."""
    present = {m for m, _ in active}
    present.update(e.tips)

    @lru_cache(maxsize=None)
    def backtrack(k):
        if not accepted.rules[k]:
            return (0, 0), frozenset()
        best = None
        for a, b in sorted(accepted.rules[k]):
            (x, y), left = backtrack(a)
            (u, v), right = backtrack(b)
            rule = (k[0], (a[0], b[0]))
            extra = int(novel and rule not in active)
            weight = (x+u+extra*int(k[0] in present), y+v+extra)
            if best is None or weight > best[0]:
                best = weight, left | right | {rule}
        return best

    candidates = [backtrack(k) for k in sorted(accepted.rules) if k[0] == e.full]
    return max(candidates, key=lambda x: x[0])


def nominate(e, held, trees, singles, charts, history, heat):
    active = model.union(trees, held)
    dropped = sorted(set(range(6))-set(held))
    recent = {p: fmean(layer[p].gain for layer in history[-4:] if p in layer) for p in charts}
    motion = {p: sum(history[-1][p].motion) for p in charts}
    novel = {p: archived_tree(e, c, active, True) for p, c in charts.items()}
    for kind in MEMORY:
        if kind == "none":
            yield kind, (), frozenset()
        elif kind in ("all", "live"):
            rights = (frozenset.union(*trees) if kind == "all" else
                      frozenset().union(*(c.splits for c in charts.values())))
            yield kind, tuple(range(6)), rights
        elif kind in ("dropped", "different"):
            i = min(dropped, key=lambda d: (-(kind == "different")*len(trees[d]-active), singles[d], d))
            yield kind, (i,), trees[i]
        else:
            def priority(p):
                return {"winner": (0, 0), "recent": (recent[p], 0), "classes": (motion[p], 0),
                        "diffusion": (round(heat[p][0], 9), 0), "contacts": novel[p][0]}[kind]
            p = min(charts, key=lambda p: (*(-v for v in priority(p)), charts[p].price, p))
            memory = novel[p][1] if kind == "contacts" else archived_tree(e, charts[p], active, False)[1]
            check(memory <= charts[p].splits and
                  e.score(e.read(frozenset(m for m, _ in memory if m != e.full))) == charts[p].price,
                  "bad minimizing witness")
            yield kind, p, memory


def freeze(e, out):
    choices = {(int(r["group"]), int(r["step"]), r["arm"]): int(r["keep"])
               for r in rows(out/"forecasts.tsv") if int(r["budget"]) == 3 and r["arm"] in ACTIONS}
    paid = {(int(r["group"]), int(r["step"]), int(r["mask"])): r for r in rows(out/"paid.tsv")}
    banks = []
    for g, group in enumerate(model.panels(out/"prefix/parent-history.tsv", 33201, 3, 16)):
        history = []
        for t in range(17):
            trees, singles = model.frame(e, group, t)
            charts, layer = {}, {}
            j = 4*(t % 5)
            for p in model.PAIRS + model.TRIPLES[j:j+4]:
                r = paid[g, t, model.bitset(p)]
                charts[p] = c = model.solve(e, model.union(trees, p))
                check(c.count == int(r["count"]) and c.price == int(r["price"]), "unpaid observation")
                motion = tuple(int(r[q]) for q in ("born", "gone", "split", "merged"))
                layer[p] = model.Offer(p, c.price, int(r["gain"]), c.count, c.splits, motion)
            history.append(layer)
            if t not in model.TIMES:
                continue
            heat = model.spectral(history, g, t)
            for policy in ACTIONS:
                keep = choices[g, t, policy]
                held = model.members(keep)
                present = model.union(trees, held)
                for kind, ids, memory in nominate(e, held, trees, singles, charts, history, heat):
                    if kind not in ("all", "live", "none"):
                        check(len(memory) == e.n-1, "wrong archive budget")
                    banks.append([g, t, policy, keep, kind, model.bitset(ids), len(memory),
                                  len(memory-present), encode(memory)])
    table(out/"archives.tsv", "group step selection keep arm source size added rights", banks)
    files = [Path(__file__), out/"lock.tsv", out/"archives.tsv"]
    table(out/"archive-lock.tsv", "file sha256", [(p.name, model.digest(p)) for p in files])
    print("sealed", len(banks), "archive decisions")


if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    cli.add_argument("source", type=Path)
    cli.add_argument("work", type=Path)
    args = cli.parse_args()
    freeze(Experiment(args.source), args.work)
