"""Causal donor-retention forecasts from paid prefixes of TBR histories.

This module never scores a future intervention. Run t17_outcomes.py only
after writing the lock. The discovery and evaluation units are six donors.
"""

import argparse
import hashlib
import itertools
from collections import Counter, defaultdict
from dataclasses import dataclass
from math import log2
from pathlib import Path
from random import Random
from statistics import fmean

from a15_founder import Experiment, check, parse, table
from a15_founder_grammar import literal
from a15_temporal import rows

N = 6
TIMES = (0, 4, 8, 12, 16)
ARMS = ("price", "single", "gain", "trailing", "transport", "third", "rights",
        "volume", "classes", "diffusion", "contrast", "shuffle")
PAIRS = list(itertools.combinations(range(N), 2))
TRIPLES = list(itertools.combinations(range(N), 3))


def bitset(ids):
    return sum(1 << i for i in ids)


def members(mask):
    return tuple(i for i in range(N) if mask & (1 << i))


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def panels(path, first, groups, last=None):
    """Use only the requested prefix, omitting later records before parsing any clades."""
    data = defaultdict(list)
    for r in rows(path):
        donor = int(r["lineage"].split("-")[0]) - first
        if not (0 <= donor < N*groups and r["phase"] == "tbr" and r["lineage"].endswith("-de-novo")):
            continue
        if last is not None and int(r["step"]) > last:
            continue
        check(len(data[donor]) == int(r["step"]), "missing donor step")
        data[donor].append(r)
    check(set(data) == set(range(groups*N)), "wrong cohort")
    for g in range(groups):
        yield [data[i] for i in range(N*g, N*(g+1))]


def frame(e, group, step):
    trees, singles = [], []
    for track in group:
        row = track[min(len(track)-1, step)]
        tree = e.read(parse(row["clades"]))
        check(tree.key.hex() == row["key"] and e.score(tree) == int(row["score"]), "invalid founder")
        trees.append(frozenset(literal(tree).items()))
        singles.append(int(row["score"]))
    return trees, singles


def union(trees, ids):
    return frozenset().union(*(trees[i] for i in ids))


@dataclass
class Accepted:
    price: int
    count: int
    rules: dict
    classes: dict
    splits: frozenset
    joins: int


def solve(e, menu):
    """Exact response DP and whole-tree acceptance classes for a paid union."""
    inside = {m: {x.profile: [0, 1, set()]} for m, x in e.tips.items()}
    work = 0
    for m, (a, b) in sorted(menu):
        check(a < b and not a & b and m == a | b, "bad production")
        dest = inside.setdefault(m, {})
        for (p, l), (q, r) in itertools.product(inside[a].items(), inside[b].items()):
            work += 1
            z, delta = e.fitch.join(p, q)
            v = delta + l[0] + r[0]
            if z not in dest or v < dest[z][0]:
                dest[z] = [v, 0, set()]
            if v == dest[z][0]:
                dest[z][1] += l[1]*r[1]
                dest[z][2].add(((a, p, l[0]), (b, q, r[0])))
    roots = {(e.full, p, r[0]): r[0]+e.fitch.join(p, e.fitch.leaves[0])[1]
             for p, r in inside[e.full].items()}
    score = min(roots.values())
    start = [k for k, v in roots.items() if v == score]
    count = sum(inside[e.full][k[1]][1] for k in start)
    # Sibling states are concrete. Parent classes are interchangeable
    # precisely for the already processed exteriors at larger spans.
    live, address, labels = {}, defaultdict(set), {}
    selected = defaultdict(set)
    selected[e.full].update(start)
    splits = set()
    for m in sorted(inside, reverse=True):
        classes = {}
        for state in sorted(selected[m]):
            sig = frozenset(address[state])
            check(m == e.full or sig, "dead interior")
            label = labels[state] = (m, classes.setdefault(sig, len(classes)))
            links = live[state] = inside[m][state[1]][2]
            for a, b in links:
                splits.add((m, (a[0], b[0])))
                for x, y in ((a, b), (b, a)):
                    address[x].add((label, y))
                    selected[x[0]].add(x)
    return Accepted(score, count, live, labels, frozenset(splits), work)


def evolution(old, new):
    # A common subtree has the same span, Fitch profile and internal cost.
    # Require a common production recursively. Equal state keys alone do
    # not suffice when a whole child language has changed.
    if old is None:
        return 0, 0, 0, 0
    alive = set()
    for state in sorted(old.rules.keys() & new.rules.keys()):
        if not old.rules[state] or any(a in alive and b in alive
                                      for a, b in old.rules[state] & new.rules[state]):
            alive.add(state)
    images, origins = defaultdict(set), defaultdict(set)
    for k in alive:
        a, b = old.classes[k], new.classes[k]
        images[a].add(b)
        origins[b].add(a)
    born = len(set(new.classes.values()) - origins.keys())
    gone = len(set(old.classes.values()) - images.keys())
    return born, gone, sum(len(v)-1 for v in images.values()), sum(len(v)-1 for v in origins.values())


@dataclass
class Offer:
    action: tuple
    score: int
    gain: int
    count: int
    features: frozenset
    motion: tuple


def spectral(history, cohort, t):
    """Two incidence walks on observed branch sets and live named splits."""
    menu = history[-1]
    obs, signal, shuffled = [], [], []
    for j, layer in enumerate(history[-4:]):
        for n in (2, 3):
            block = [r for p, r in layer.items() if len(p) == n]
            obs.extend(block)
            z = [r.gain for r in block]
            signal.extend(z)
            Random(f"T17/{cohort}/{t}/{j}/{n}").shuffle(z)
            shuffled.extend(z)
    edges = defaultdict(list)
    for i, r in enumerate(obs):
        for k in r.features:
            edges[k].append(i)
    for i, r in enumerate(obs):
        edges[("action", r.action)].append(i)
    # Stable summation order independent of the hash seed.
    incident = [list() for _ in obs]
    lists = [edges[k] for k in sorted(edges, key=repr) if len(edges[k]) < len(obs)]
    for k, items in enumerate(lists):
        for i in items:
            incident[i].append(k)

    def smooth(values):
        avg = [fmean(values[i] for i in cells) for cells in lists]
        return [fmean(avg[k] for k in row) for row in incident]

    once = smooth(signal)
    twice = smooth(once)
    permuted = smooth(smooth(shuffled))
    indices = range(len(obs)-len(menu), len(obs))
    return {obs[i].action: (twice[i], signal[i]-once[i], permuted[i]) for i in indices}


def rank(history, prices, trees, cohort, t, k):
    paid = history[-1]
    heat = spectral(history, cohort, t)
    # Extrapolate at most four steps from the recent observed secant.
    dt = min(t, 4)
    today = prices[t]
    projected = [p + (p-prices[t-dt][i])*(4/dt if dt else 0) for i, p in enumerate(today)]
    recent = {p: fmean(obs[p].gain for obs in history[-4:] if p in obs) for p in PAIRS}
    residual = {}
    for trial in history[-5:]:
        for q, r in trial.items():
            if len(q) == 3:
                residual[q] = r.gain-max(trial[p].gain for p in itertools.combinations(q, 2))
    predictions = {}
    for s in itertools.combinations(range(N), k):
        pairs = list(itertools.combinations(s, 2))
        triples = list(itertools.combinations(s, 3))
        price = min(r.score for p, r in paid.items() if set(p) <= set(s))
        transport = max(recent[p]-min(projected[i] for i in p) for p in pairs)
        third = max([transport] + [max(recent[p] for p in itertools.combinations(q, 2))
                                    + residual.get(q, 0)-min(projected[i] for i in q) for q in triples])
        estimates = dict(price=-price, single=-min(today[i] for i in s),
                         gain=max(paid[p].gain for p in pairs),
                         trailing=max(recent[p] for p in pairs), transport=transport,
                         third=third, rights=len(union(trees, s)),
                         volume=max(log2(paid[p].count) for p in pairs if paid[p].score ==
                                    min(paid[q].score for q in pairs)),
                         classes=sum(sum(paid[p].motion) for p in pairs))
        for d, key in enumerate(("diffusion", "contrast", "shuffle")):
            estimates[key] = fmean(heat[p][d] for p in pairs)
        predictions[s] = estimates
    for m in ARMS:
        order = sorted(predictions, key=lambda s: (-round(predictions[s][m], 9),
                                                   -predictions[s]["price"], s))
        yield [cohort, t, k, m, bitset(order[0]),
               len({round(v[m], 9) for v in predictions.values()}), ",".join(str(bitset(s)) for s in order)]


def freeze(e, source, out, first, groups):
    out.mkdir(exist_ok=True, parents=True)
    records, forecasts, observed = [], [], []
    for g, group in enumerate(panels(source, first, groups, TIMES[-1])):
        history, prices, prev = [], [], {}
        for t in range(TIMES[-1]+1):
            trees, singles = frame(e, group, t)
            for i, track in enumerate(group):
                observed.append([g, t, i, track[min(t,len(track)-1)]["key"], singles[i]])
            layer = {}
            j = 4*(t % 5)
            for p in PAIRS + TRIPLES[j:j+4]:
                chart = solve(e, union(trees, p))
                gain = min(singles[i] for i in p) - chart.price
                check(gain >= 0, "paid menu lost an input")
                motion = evolution(prev.get(p), chart)
                layer[p] = Offer(p, chart.price, gain, chart.count, chart.splits, motion)
                records.append([g, t, bitset(p), chart.price, gain, chart.count, chart.joins,
                                len(chart.splits), len(chart.rules), len(set(chart.classes.values())), *motion])
                prev[p] = chart
            history.append(layer)
            prices.append(singles)
            if t in TIMES:
                for k in (2, 3, 4):
                    forecasts.extend(rank(history, prices, trees, g, t, k))
    table(out/"observed.tsv", "group step donor key score", observed)
    table(out/"paid.tsv", "group step mask price gain count joins splits states classes born gone split merged", records)
    table(out/"forecasts.tsv", "group step budget arm keep distinct ranking", forecasts)
    files = [Path(__file__), out/"observed.tsv", out/"paid.tsv", out/"forecasts.tsv"]
    table(out/"lock.tsv", "file sha256", [(p.name, digest(p)) for p in files])
    print("sealed", len(forecasts), "decisions with", len(records), "paid observations")


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    for name in ("source", "founders", "out"):
        cli.add_argument(name, type=Path)
    cli.add_argument("--first", type=int, default=33101)
    cli.add_argument("--groups", type=int, default=3)
    args = cli.parse_args()
    freeze(Experiment(args.source), args.founders/"parent-history.tsv", args.out, args.first, args.groups)
