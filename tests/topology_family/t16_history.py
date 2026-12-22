"""Observed founder sequences. Use only a length-three causal window for prediction."""

from argparse import ArgumentParser
from collections import Counter, defaultdict
from pathlib import Path
from statistics import fmean

from a15_founder import Experiment, nni, parse
from a15_founder_grammar import literal, add, chart
from a15_temporal import rows
from campaign import table
from optimal import check


def scan(e, record):
    tree = e.read(parse(record["clades"]))
    score = e.score(tree)
    check(tree.key.hex() == record["key"] and score == int(record["score"]), "wrong snapshot")
    menu = {a: (score - e.score(e.move(tree, a)), lost, parent) for a, lost, parent in nni(tree)}
    check(len(menu) == 2*(e.n-2), "not binary")
    return tree, menu


def filters(past):
    # Hypergraph random walk. Normalize by number of incident rights and
    # their cardinality. A time-independent action vertex crosses frames.
    edges, gain = defaultdict(list), {}
    last = len(past)-1
    for t, menu in enumerate(past):
        for a, (g, lost, parent) in menu.items():
            gain[t, a] = g
            for mask in (*a, lost, parent, a[0] | a[1]):
                edges[t, mask].append((t, a))
            edges[-1, a].append((t, a))

    def apply(signal, temporal):
        z = defaultdict(float)
        for (t, _), cells in edges.items():
            if not temporal and t != last:
                continue
            mean = fmean(signal[c] for c in cells)
            for cell in cells:
                z[cell] += mean
        return {k: v / (6 if temporal else 5) for k, v in z.items()}

    heat = apply(gain, True)
    low = apply(heat, True)
    local = apply(apply(gain, False), False)
    out = {}
    for a, (g, _, _) in past[-1].items():
        history = [menu[a][0] for menu in past if a in menu]
        k = last, a
        out[a] = dict(direct=g, dwell=len(history), history=fmean(history),
                      local=local[k], space_time=low[k], contrast=g-low[k],
                      drift=low[k]-local[k])
    return out


def rank_window(name, i, pre, nxt, past, following, metrics):
    scores = filters(past)
    live = past[-1]
    for task in ("all", "latent"):
        pool = [a for a in live if task == "all" or live[a][0] <= 0]
        gains = {a: max(0, following[a][0]) if a in following else 0 for a in pool}
        if not any(gains.values()):
            continue
        for arm in next(iter(scores.values())):
            # Let the extra operator break direct price ties only.
            rank = sorted(pool, key=lambda a: (-live[a][0], -round(scores[a][arm], 9), a))
            if arm == "direct":
                baseline = rank[0]
            pos = next(idx for idx, a in enumerate(rank, 1) if gains[a])
            metrics.append([name, i, pre, nxt, task, arm, len(pool), sum(g > 0 for g in gains.values()),
                            int(rank[0] != baseline), pos, gains[rank[0]], max(gains.values())])


def main(source, held, out):
    e = Experiment(source)
    histories = defaultdict(list)
    for r in rows(held/"parent-history.tsv"):
        histories[r["lineage"]].append(r)
    metrics, windows = [], []
    for name, records in histories.items():
        past, trees, seen = [], [], set()
        prior = None
        for i, record in enumerate(records):
            if prior and record["key"] == prior["key"]:
                continue
            tree, menu = scan(e, record)
            if past:
                prev = past[-1]
                retained = set(prev) & set(menu)
                better = {a for a in menu if menu[a][0] > 0}
                rank_window(name, i, prior["phase"], record["phase"], past, menu, metrics)
                rules = defaultdict(set)
                for t in trees[-2:] + [tree]:
                    for c, (a, b) in literal(t).items():
                        add(rules, c, a, b)
                best, count, witness, total, work, peak = chart(e, rules, limit=50000)
                observed = min(e.score(t) for t in trees[-2:] + [tree])
                if best is not None:
                    check(e.score(e.read(witness)) == best <= observed, "grammar window")
                windows.append([name, i, prior["phase"], record["phase"], prior["score"], record["score"],
                                len(retained), len(set(prev)-retained), len((set(menu)-retained) & seen),
                                sum(prev[a][0] != menu[a][0] for a in retained), len(better),
                                len(better - retained), len(better & retained),
                                sum(prev[a][0] <= 0 for a in better & retained), observed,
                                best, count, total, work, peak])
            prior = record
            seen.update(menu)
            past = (past + [menu])[-3:]
            trees = (trees + [tree])[-2:]
        print(name, len(records), "observations", flush=True)
    table(out/"windows.tsv", "lineage index before after score next retained lost returned repriced "
          "profitable new live latent observed grammar count total joins peak", windows)
    table(out/"ranks.tsv", "lineage index before after task arm pool winners changed first gain best", metrics)
    counts = defaultdict(Counter)
    for name, i, pre, nxt, task, arm, size, n, changed, pos, gain, best in metrics:
        for phase in ("all", nxt):
            counts[phase, task, arm].update(windows=1, altered=changed, hit1=pos == 1, hit8=pos <= 8,
                                             hit32=pos <= 32, first=pos, gain=gain, regret=best-gain)
    fields = "windows altered hit1 hit8 hit32 first gain regret"
    table(out/"window-summary.tsv", "phase task arm " + fields, (
        [*k, *(s[f] for f in fields.split())] for k, s in counts.items()))


if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    for name in ("source", "held", "out"):
        cli.add_argument(name, type=Path)
    args = cli.parse_args()
    main(args.source, args.held, args.out)
