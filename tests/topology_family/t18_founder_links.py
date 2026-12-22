"""Did an earlier move make a later accepted address legal for the first time?

This retrospective diagnostic conditions on an observed native step. It
does not know the next tree or any later selection when naming targets.
"""

from argparse import ArgumentParser
from collections import Counter, defaultdict
from pathlib import Path
from random import Random

from a15_founder import check, parse, table
from a15_founder_native import read
from t18_founder_addresses import TRAIN, PINS, Shape, decode, trajectories
from t18_founder_predict import attest


class Named:
    n = 297
    full = (1 << n) - 1
    tips = {1 << i: None for i in range(297)}


def runs(archive, event_file, known):
    events = defaultdict(dict)
    for r in read(event_file):
        events[r["lineage"]][int(r["step"])] = decode(r)
    for path in archive:
        for name, seq in trajectories(path).items():
            states = [Shape(Named, parse(t["clades"])) for t in seq]
            check(len(events[name]) == len(seq) - 2, "path coverage")
            active = [{i for i, a in enumerate(known) if t.legal(a)} for t in states]
            used = [known.index(a) if a in known else -1 for a in events[name].values()]
            yield name, used, active


def reveal(used, active):
    ever = set(active[0])
    for step, a in enumerate(used):
        new = active[step+1] - ever
        desired = new & set(used[step+1:])
        yield step, a, ever, new, desired
        ever.update(new)


def analyze(root, out, publish):
    attest(out)
    known = list(map(decode, read(out / "dictionary.tsv")))
    old = [root / TRAIN / n for n in PINS]
    graph, stages = defaultdict(Counter), defaultdict(Counter)
    popularity = Counter()
    for name, used, active in runs(old, out / "training.tsv", known):
        check(-1 not in used, "training dictionary incomplete")
        for step, a, _, _, desired in reveal(used, active):
            for b in sorted(desired):
                graph[a][b] += 1
                stages[step][b] += 1
                popularity[b] += 1
    edges = Counter()
    ledger = []
    summary = defaultdict(Counter)
    for name, used, active in runs([out], out / "events.tsv", known):
        rng = Random(4448 + int(name[:5]))
        for step, a, ever, new, desired in reveal(used, active):
            for b in sorted(desired):
                delay = used.index(b, step + 1) - step
                edges[a, b] += 1
                ledger.append([name, step, a, b, delay, graph[a][b], stages[step][b], popularity[b]])
            latent = set(range(len(known))) - ever
            for minimum in (1, 4, 12):
                offers = sorted(b for b, count in graph[a].items() if count >= minimum and b in latent)
                ranks = {
                    "source": offers,
                    "time": sorted(latent, key=lambda b: (-stages[step][b], -popularity[b], b)),
                    "popular": sorted(latent, key=lambda b: (-popularity[b], b)),
                    "shuffled": rng.sample(sorted(latent), len(offers))
                }
                for method, ordered in ranks.items():
                    offered = set(ordered[:len(offers)])
                    s = summary[minimum, method]
                    s["transactions"] += 1
                    s["forecast_steps"] += int(bool(offers))
                    s["offered"] += len(offered)
                    s["opened"] += len(offered & new)
                    s["selected"] += len(offered & desired)
                    s["actual"] += len(desired)
    table(publish / "t18-founder-links.tsv",
          "predecessor target training held",
          [[a, b, graph[a][b], edges[a, b]] for a, b in
           sorted(set(edges) | {(a, b) for a, counts in graph.items() for b in counts})])
    table(out / "activation.tsv", "lineage step predecessor target delay source time popular", ledger)
    labels = "transactions forecast_steps offered opened selected actual"
    table(publish / "t18-founder-activation.tsv", "minimum method " + labels,
          [[a, b, *(s[k] for k in labels.split())] for (a, b), s in sorted(summary.items())])


if __name__ == "__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("root", type=Path)
    p.add_argument("out", type=Path)
    p.add_argument("publish", type=Path)
    a = p.parse_args()
    analyze(a.root, a.out, a.publish)
