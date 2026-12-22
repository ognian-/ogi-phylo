"""Exploratory synchronized TBR histories. Forecast the next valuable grammar union."""

from argparse import ArgumentParser
from collections import Counter, defaultdict
from itertools import combinations
from pathlib import Path
from statistics import fmean

from a15_founder import Experiment, parse
from a15_founder_grammar import literal, chart, add
from a15_temporal import rows
from campaign import table
from optimal import check


def observe(e, held, out):
    series = defaultdict(list)
    for r in rows(held/"parent-history.tsv"):
        if r["phase"] == "tbr" and r["lineage"].endswith("-de-novo"):
            strand = series[int(r["lineage"].split("-")[0])]
            check(len(strand) == int(r["step"]), "missing TBR step")
            t = e.read(parse(r["clades"]))
            check(e.score(t) == int(r["score"]), "parent score")
            strand.append((e.score(t), literal(t)))
    check(len(series) == 6, "donor population")
    pairs = list(combinations(sorted(series), 2))
    snapshots, evidence, prev = [], [], {}
    for step in range(max(map(len, series.values()))):
        trees = {i: track[min(step, len(track)-1)] for i, track in series.items()}
        incumbent = min(v[0] for v in trees.values())
        frame = {}
        for cohort in [*pairs, tuple(sorted(series))]:
            key = tuple((i, min(step, len(series[i])-1)) for i in cohort)
            if key not in prev:
                rules = defaultdict(set)
                for i in cohort:
                    for m, (a, b) in trees[i][1].items():
                        add(rules, m, a, b)
                score, count, witness, total, work, peak = chart(e, rules, limit=50000)
                if score is not None:
                    check(e.score(e.read(witness)) == score <= min(trees[i][0] for i in cohort),
                          "invalid witness")
                prev[key] = score, count, total, work, peak
            score, count, total, work, peak = prev[key]
            best = min(trees[i][0] for i in cohort)
            evidence.append([step, ",".join(map(str, cohort)), incumbent, best, score, count, total, work, peak])
            if len(cohort) == 2:
                check(score is not None, "pair cap")
                frame[cohort] = best-score, incumbent-score, score
        snapshots.append(frame)
    table(out/"cohorts.tsv", "step cohort incumbent best score count total work peak", evidence)
    return snapshots


def forecasts(frames, t):
    # All features can be computed immediately after paying for the current pairs.
    panel = frames[t]
    w = defaultdict(int)
    for (a, b), (gain, _, _) in panel.items():
        w[a, b] = w[b, a] = gain
    ids = sorted({i for i, j in panel} | {j for i, j in panel})
    degree = {a: sum(w[a, j] for j in ids) for a in ids}
    values = {}
    for (a, b), (gain, _, price) in panel.items():
        # Off-edge paths of length three. Drop immediate backtracking and
        # walks through the target pair itself. Internal nodes normalized.
        walk = sum(w[a, i]*w[i, j]*w[j, b] / max(1, degree[i]*degree[j])
                   for i in ids for j in ids if i not in (a, b) and j not in (a, b))
        history = [f[a, b][0] for f in frames[max(0, t-3):t+1]]
        values[a, b] = dict(price=-price, gain=gain, recent=fmean(history),
                            degree=degree[a]+degree[b]-2*gain, walk=walk)
    return values


def compare(frames, out):
    tests, summary = [], defaultdict(Counter)
    for t in range(len(frames)):
        scores = forecasts(frames, t)
        for h in (1, 4):
            if t+h >= len(frames):
                continue
            future = frames[t+h]
            for task in ("relative", "population", "new"):
                menu = [p for p in scores if task != "new" or frames[t][p][0] == 0]
                value = {p: max(0, future[p][task == "population"]) for p in menu}
                best = max(value.values(), default=0)
                if best == 0:
                    continue
                for m in scores[menu[0]]:
                    def rank(p):
                        return -scores[p][m], -scores[p]["price"], p
                    order = sorted(menu, key=rank)
                    chosen = order[0]
                    if m == "price":
                        baseline = chosen
                    i = next(i for i, p in enumerate(order, 1) if value[p])
                    active = len({scores[p][m] for p in menu}) > 1
                    tests.append([t, h, task, m, *chosen, len(menu), sum(v > 0 for v in value.values()),
                                  int(active), int(chosen != baseline), i, value[chosen], best])
                    summary[h, task, m].update(tests=1, varying=active, changed=chosen != baseline,
                                               hit1=i == 1, hit3=i <= 3, gain=value[chosen],
                                               regret=best-value[chosen])
    table(out/"pair-ranks.tsv", "step horizon task arm left right pairs good varying changed first gain best", tests)
    fields = "tests varying changed hit1 hit3 gain regret"
    table(out/"pair-study.tsv", "horizon task arm " + fields, (
        [*k, *(s[f] for f in fields.split())] for k, s in sorted(summary.items())))


if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    for name in ("source", "held", "out"):
        cli.add_argument(name, type=Path)
    args = cli.parse_args()
    compare(observe(Experiment(args.source), args.held, args.out), args.out)
