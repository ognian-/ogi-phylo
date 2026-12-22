"""Prospective d10 ranking and plateau tests. Freeze before grading."""
from argparse import ArgumentParser
from collections import Counter, defaultdict
from pathlib import Path
from random import Random

from a15_founder import Experiment, check, parse, proper, table
from a15_founder_native import digest, read
from t17_founder_starts import assignments
from t18_founder_addresses import TRAIN, PINS, Shape, apply, decode, encode, trajectories
from t18_founder_grade import guarded
from t18_founder_links import runs, reveal
from t18_founder_predict import Bank, attest

OLD = "larch3-A18-B18.gDtsiCTc/founder"
FILES = ("protocol.txt", "direct.tsv", "forecast.tsv", "forecast-work.tsv", "method.txt")
HEADER = "lineage family m d x origin price joins"
METRICS = ("eligible probes joins quotes matches_first first_five strict ties losses "
           "gain strict_exists neutral_exists loss_only strict_hit neutral_hit loss_hit").split()


def freeze(root, out):
    check(not (out / "forecast.sha256").exists(), "use a fresh directory")
    check(digest(out / "protocol.txt") ==
          "12a2ae55e230afdaf386b06bebfcfc744cbab97d8aa80746a86620868a9bd64e", "seed protocol")
    old = root / OLD
    attest(old)
    validation = root / "larch3-strassen-xxxiii-xxxvii.9PLdy7fy/validation-prices.tsv"
    check(digest(validation) == "51c114d75c1382a43fc985f2b6381ec553379280925b0cbf457e96250f3ec4b9" and
          digest(old / "prices.tsv") == "5c81807672e7d844ff34f3d3c658212a868add7215f064abd06ebbb10c94300e",
          "seen menus changed")
    used = {decode(r) for path in (old / "prices.tsv", validation) for r in read(path)}
    seen = {r["key"] for path in (old / "direct.tsv", old / "validation/starts.tsv") for r in read(path)}
    e = Experiment(root)
    bank = Bank(old, e)
    lengths = Counter(n for rows in bank.events.values() for n, *_ in rows)
    prefs = [Counter(), Counter()]
    for a, observations in bank.events.items():
        for n, step, gain, _ in observations:
            for scores, t in zip(prefs, (lengths[n]-1-step, step), strict=True):
                scores[a] += gain*(1+3*t//lengths[n])
    data = []
    draws = read(out / "direct.tsv")
    check(len(draws) == 36, "incomplete cohort")
    for row in draws:
        key = row["key"]
        shape = Shape(e, parse(row["clades"]))
        check(key not in seen and all(s.clades != shape.clades for s in bank.training.values()),
              "prior direct tree")
        seen.add(key)
        menu, order = bank.priorities(shape, key)
        for tag, scores in zip(("thirds", "late"), prefs, strict=True):
            order[tag] = sorted(menu, key=lambda a: (-scores[a], a))
        fresh = [a for a in order["rewire"] if a not in used]
        for tag, candidate in (("all", order["rewire"]), ("disjoint", fresh)):
            order[tag+"-lex"] = sorted(candidate, key=encode)
            order[tag+"-reverse"] = list(reversed(order[tag+"-lex"]))
            order[tag+"-numeric"] = sorted(candidate, reverse=True)
        for tag, ranking in order.items():
            for i, a in enumerate(ranking):
                data.append([row["lineage"], tag, i+1, *encode(a)])
    table(out / "forecast.tsv", "lineage method rank m d x", data)
    table(out / "forecast-work.tsv", "metric count", sorted(bank.work.items()))
    (out / "method.txt").write_text(digest(Path(__file__))+"\n")
    (out / "forecast.sha256").write_text(assignments(out, FILES))


def bill(rank, prices, target, cap):
    # The overflow quote is charged as an observation. Do not retain
    # either its gain or any later address in this ranking.
    p, q, joins = [], 0, 0
    for a in rank[:5]:
        q += 1
        if cap and joins + prices[a][1] > cap:
            break
        joins += prices[a][1]
        p.append(a)
    best = max((prices[a][0] for a in p), default=None)
    optimum = max((prices[a][0] for a in rank), default=None)
    value = max(0, best or 0)
    condition = lambda x: [x is not None and x > 0, x == 0, x is not None and x < 0]
    return [len(rank), len(p), joins, q, int(target[0] in p), sum(a in p for a in target[:5]),
            *map(int, condition(best)), value, *map(int, condition(optimum)),
            *(int(c and best == optimum) for c in condition(optimum))]


def activation(root, old, out, publish, bank):
    known = bank.known
    history = [root / TRAIN / n for n in PINS]
    graph, stages = defaultdict(Counter), defaultdict(Counter)
    rates, starts = Counter(), Counter()
    for _, used, active in runs(history, old / "training.tsv", known):
        for step, a, _, _, desired in reveal(used, active):
            graph[a].update(desired)
            stages[step].update(desired)
            rates[step] += 1
            starts[a] += 1
    # Directed response rows G[u,v] predict a newly arriving, later-used
    # address v. Order-one graph diffusion of the residual above the
    # temporal baseline uses the lazy row-stochastic normalization of G G'.
    forecast = Counter()
    for _, used, active in runs(history, old / "training.tsv", known):
        for step, a in enumerate(used):
            for b, k in stages[step].items():
                forecast[a, b] += k/rates[step]
    support = sorted({b for g in graph.values() for b in g})
    smoothed = Counter()
    for a in graph:
        weights = {c: sum(graph[a][j]*graph[c][j] for j in support) for c in graph}
        if sum(weights.values()):
            weights[a] += sum(weights.values())
            for b in support:
                smoothed[a, b] = sum(v*(graph[c][b]-forecast[c, b])/starts[c]
                                    for c, v in weights.items())/sum(weights.values())
    data, summary = [], defaultdict(Counter)
    for name, used, active in runs([out], out / "events.tsv", known):
        rng = Random(881294 + int(name[:5]))
        for step, a, ever, new, desired in reveal(used, active):
            # Score every still latent address. Equal one-offer budget
            # even if a predecessor was unseen or the training row empty.
            pool = sorted(set(range(len(known)))-ever)
            mode = {"timing": lambda b: stages[step][b],
                    "activation": lambda b: graph[a][b],
                    "residual": lambda b: stages[step][b]/max(1,rates[step])+smoothed[a, b],
                    "shuffle": lambda b: rng.random()}
            for tag, score in mode.items():
                choice = sorted(pool, key=lambda b: (-round(score(b), 12), b))[:1]
                opened, hit = len(new.intersection(choice)), len(desired.intersection(choice))
                summary[tag].update(steps=1, offers=len(choice), opened=opened, hit=hit, actual=len(desired))
                data.append([name, step, a, tag, choice[0] if choice else "-", opened, hit, len(desired)])
    table(out / "activation.tsv", "lineage step previous method offer opened hit actual", data)
    fields = ("steps", "offers", "opened", "hit", "actual")
    table(publish / "t19-activation.tsv", "method " + " ".join(fields),
          [[tag, *(r[x] for x in fields)] for tag, r in summary.items()])


def grade(root, out, publish):
    check((out / "forecast.sha256").read_text() == assignments(out, FILES) and
          digest(Path(__file__)) == (out / "method.txt").read_text().strip(), "forecast drift")
    e = Experiment(root)
    old = root / OLD
    attest(old)
    bank = Bank(old, e)
    recurrent = min(bank.known, key=lambda a: (-sum(r[2] for r in bank.events[a]), a))
    check(recurrent[0].bit_count() == 6, "recurrent address")
    orders = defaultdict(lambda: defaultdict(list))
    for r in read(out / "forecast.tsv"):
        orders[r["lineage"]][r["method"]].append(decode(r))
    motifs = Path(__file__).resolve().parents[2] / "publication/A18-B18/t18-founder-motifs.tsv"
    check(digest(motifs) == "b47db1c4e5dc9fd4b098497333d98942ac0866357a8030a1cbbabf598b96b925", "old motifs")
    letters = list(dict.fromkeys(a for r in read(motifs) for a in
                                (decode(r), tuple(int(r[k+"2"], 16) for k in ("m","d","x")))))
    verify, totals = defaultdict(set), defaultdict(Counter)
    details, prices, events, paired = [], [], [], []
    names = set()
    for n, seq in trajectories(out).items():
        t = Shape(e, parse(seq[0]["clades"])).render(e)
        source = e.score(t)
        used, terminal = guarded(e, t, bank, out, seq, events, verify, [])
        actual = [a for i, a in sorted((j, k) for k, v in used.items() for j in v)]
        check(len(actual) >= 5 and n in orders, "short test trajectory")
        names.add(n)
        local = {}
        for tag in ("history", "rewire"):
            for a in orders[n][tag]:
                before = e.work["join"]
                trial = apply(e, t, a)
                after = e.score(trial)
                local[a] = (source-after, e.work["join"]-before)
                prices.append([n, tag, *encode(a), source, after, local[a][1]])
                verify[after].add(proper(trial))
        for mode, ranking in orders[n].items():
            for exclude in (0, 1):
                if exclude and mode.startswith(("rewire", "all-", "disjoint-")):
                    continue
                rank = [a for a in ranking if not exclude or a != recurrent]
                for cap in (80, 0):
                    key = (exclude, cap, mode)
                    values = bill(rank, local, actual, cap)
                    details.append([n, *key, *values])
                    totals[key].update(dict(zip(METRICS, values, strict=True)))
        anchor = terminal.render(e)
        start = e.score(anchor)
        base = e.work.copy()
        pairs, controls, wins, other, best = 0, 0, 0, 0, start
        for i, a in enumerate(letters):
            if not terminal.legal(a):
                continue
            t1 = apply(e, anchor, a)
            check(e.score(t1) >= start, "not a plateau")
            for j, b in enumerate(letters):
                if i == j or not Shape(e, proper(t1)).legal(b):
                    continue
                t2 = apply(e, t1, b)
                price = e.score(t2)
                verify[price].add(proper(t2))
                named = {i,j} in ({0,1},{1,2},{3,4})
                pairs += named
                controls += not named
                wins += named and price < start
                other += (not named) and price < start
                if price < best:
                    best = price
                    e.export(t2, out / f"held-{n}.pb")
        paired.append([n, start, pairs, controls, wins, other, best, e.work["probe"]-base["probe"],
                       e.work["join"]-base["join"]])
    check(names == set(orders) and len(names) == 36, "missing test")
    e.verify(verify)
    table(out / "events.tsv", "lineage step gain both native_evals id active first m d x key", events)
    table(out / "prices.tsv", HEADER, prices)
    header = "exclude cap mode " + " ".join(METRICS)
    table(out / "coverage.tsv", "lineage " + header, details)
    table(publish / "t19-rank.tsv", header,
          [[*key, *(stats[f] for f in METRICS)] for key, stats in sorted(totals.items())])
    table(publish / "t19-pairs.tsv", "lineage start pairs controls wins other best probes joins", paired)
    table(out / "founder-work.tsv", "meter value", sorted(e.work.items()))
    activation(root, old, out, publish, bank)


if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    cli.add_argument("phase", choices=("freeze", "grade"))
    for name in ("source", "out", "publish"):
        cli.add_argument(name, type=Path)
    opt = cli.parse_args()
    if opt.phase == "freeze":
        freeze(opt.source, opt.out)
    else:
        grade(opt.source, opt.out, opt.publish)
