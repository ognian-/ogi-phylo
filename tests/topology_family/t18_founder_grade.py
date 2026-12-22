"""Audit T18 frozen rankings, known routes, native adoptions and controls."""

from argparse import ArgumentParser
from collections import Counter, defaultdict
from itertools import permutations
from pathlib import Path

from a15_founder import Experiment, check, nni, parse, proper, table
from a15_founder_native import digest, read
from t18_founder_addresses import Shape, apply, decode, describe, encode, trajectories
from t18_founder_predict import Bank, MODES, attest


def guarded(e, root, bank, out, seq, history, verify, coverage):
    n = seq[0]["lineage"]
    check(seq[0]["key"] == root.key.hex(), "direct mismatch")
    initial = left = Shape(e, proper(root))
    events, windows = defaultdict(list), []
    for i, current in enumerate(seq[1:]):
        p = out / current["path"]
        check(digest(p) == current["sha256"] and i == int(current["step"]), "TBR ledger or step")
        quote = dict(w.split("=") for w in p.with_suffix(".txt").read_text().split()[1:])
        before, after = int(seq[i]["score"]), int(current["score"])
        check(quote["status"] == "complete" and quote["skipped"] == "0" and
              before == int(quote["start"]) and after == int(quote["best"]) and
              (before > after) == (i + 2 < len(seq)), "TBR quote")
        right = Shape(e, parse(current["clades"]))
        t = right.render(e)
        check(t.key.hex() == current["key"] and e.score(t) == after, "native TBR endpoint")
        verify[after].add(right.clades)
        coverage.append([n, i, *(int(left.legal((*a, 0))) for a in bank.abc), int(left.legal(bank.xy)),
                         int(left.legal(bank.h))])
        if before == after:
            break
        a = describe(e, left, right, current["key"])
        check(a is not None, "unrecoverable transaction")
        ix = bank.known.index(a) if a in bank.events else -1
        windows.append(left)
        first = next(j for j, t in enumerate(windows) if t.legal(a))
        events[a].append(i)
        history.append([n, i, before - after, quote["both"], quote["evaluated"], ix,
                        int(initial.legal(a)), first, *encode(a), current["key"]])
        left = right
    return events, right


def legacy(e, n, phase, t, bank, events, verify, trials, motifs):
    baseline = e.score(t)
    for label, a in (("XY", bank.xy), ("H68", bank.h)):
        m, d, x = a
        u = (*bank.x, 0) if label == "XY" else (m, 0, x)
        v = (m, d, 0)
        first, second = apply(e, t, u), apply(e, t, v)
        fwd = apply(e, first, v) if first else None
        rev = apply(e, second, u) if second else None
        paired = apply(e, t, a)
        if paired:
            check(fwd and rev and fwd.key == rev.key == paired.key, "coupled endpoint")
        values = []
        for child in (first, second, fwd, rev):
            value = e.score(child) if child else None
            if child:
                verify[value].add(proper(child))
            values.append(value)
        chosen = events.get(a, []) if phase == "direct" else []
        trials.append([n, phase, label, baseline, int(bool(paired)), *values,
                       int(bool(paired and baseline - e.score(paired) == 2)),
                       min(chosen, default=None), int(any(i < 5 for i in chosen))])
    states = {"": t}
    scores = {"": baseline}
    for size in (1, 2, 3):
        for order in permutations("ABC", size):
            path = "".join(order)
            if path[:-1] in states:
                trial = e.move(states[path[:-1]], bank.abc["ABC".index(path[-1])])
                if trial:
                    states[path] = trial
                    scores[path] = e.score(trial)
                    verify[scores[path]].add(proper(trial))
    motifs.append([n, phase, baseline, min(scores.values()), *(scores.get(p, "-") for p in PATHS)])


PATHS = ["".join(w) for k in (1, 2, 3) for w in permutations("ABC", k)]
METRICS = ("starts probes joins refs strict gain hit_first hit5 hit_any early_moves "
           "later_moves first_equal better_nni")
BUDGETS = {"one": (1, None), "five": (5, None), "twenty": (20, None), "all": (None, None),
           "units150": (None, 150), "units600": (None, 600)}


def compile_orders(e, n, origin, score, methods, bank, events, details, verify):
    controls = set(methods["history"])
    check(all(set(methods[k]) == controls and len(methods[k]) == len(controls) for k in MODES[:-1]),
          "inconsistent menu")
    t = Shape(e, proper(origin))
    check(controls == {a for a in bank.known if t.legal(a)}, "missing action")
    check(len(methods["rewire"]) == len(controls) and not set(methods["rewire"]) & set(bank.known),
          "unmatched control")
    prices = {}
    for family, acts in (("memory", sorted(controls)), ("rewire", methods["rewire"]),
                         ("nni", [(*a, 0) for a, _, _ in nni(origin)])):
        check(family != "nni" or len(acts) == 590, "NNI coverage")
        best = score
        for a in acts:
            before = e.work.copy()
            trial = apply(e, origin, a)
            check(trial is not None, "illegal prefix")
            value = e.score(trial)
            cost = e.work - before
            check(cost["probe"] == cost["reference"] == 1, "probe cost")
            if value < best or value <= score and family == "memory":
                verify[value].add(proper(trial))
                best = min(value, best)
            prices[a] = (value, cost["join"])
            if family != "nni":
                details.append([n, family, *encode(a), score, value, cost["join"],
                                min(events.get(a, ()), default=None), trial.key.hex()])
        if family == "nni":
            methods["nni"] = acts
    return prices


def grade(root, out, publish):
    attest(out)
    e = Experiment(root)
    bank = Bank(out, e)
    verify = defaultdict(set)
    ranks = defaultdict(lambda: defaultdict(list))
    for row in read(out / "ranking.tsv"):
        ranks[row["lineage"]][row["method"]].append(decode(row))
    reservations = {r["lineage"]: r for r in read(out / "reservations.tsv")}
    ledger, history, coverage, details, trials, motifs, profiles = [], [], [], [], [], [], []
    totals = defaultdict(Counter)
    for n, seq in trajectories(out).items():
        panel = "warm" if n.endswith("natural") else "de-novo"
        direct = Shape(e, parse(seq[0]["clades"]))
        t = direct.render(e)
        score = e.score(t)
        verify[score].add(direct.clades)
        events, terminal = guarded(e, t, bank, out, seq, history, verify, coverage)
        final = terminal.render(e)
        legacy(e, n, "direct", t, bank, events, verify, trials, motifs)
        for rec in trials[-2:]:
            check(rec[4] == int(reservations[n][rec[2]]), "unsealed trigger")
        legacy(e, n, "terminal", final, bank, events, verify, trials, motifs)
        acts = ranks[n]
        prices = compile_orders(e, n, t, score, acts, bank, events, details, verify)
        nni_best = min(score, *(prices[a][0] for a in acts["nni"]))
        native = int(seq[1]["score"])
        check(min(p[0] for p in prices.values()) >= native, "better than native exhaustive TBR")
        profiles.append([n, score, nni_best, native, len(acts["history"]),
                         min(score, *(prices[a][0] for a in acts["history"])),
                         sum(prices[a][0] < score for a in acts["history"]),
                         sum(prices[a][0] < score for a in acts["rewire"])])
        for method, choices in acts.items():
            for budget, (width, units) in BUDGETS.items():
                if method == "nni" and budget != "all":
                    continue
                probes, joins, best = 0, 0, score
                selected = []
                for act in choices:
                    price, effort = prices[act]
                    if ((width is not None and probes == width) or
                            (units is not None and joins + effort + probes + 1 > units)):
                        break
                    probes += 1
                    joins += effort
                    best = min(best, price)
                    selected.extend(events.get(act, ()))
                values = [1, probes, joins, probes, int(best < score), score - best, int(0 in selected),
                          int(any(i < 5 for i in selected)), int(bool(selected)), sum(i < 5 for i in selected),
                          len(selected), int(best == native), int(best < nni_best)]
                totals[panel, budget, method].update(dict(zip(METRICS.split(), values, strict=True)))
                ledger.append([n, budget, method, score, best, *values[1:]])
        print("graded", n, flush=True)
    e.verify(verify)
    table(out / "events.tsv", "lineage step gain both native_evals id active first m d x key", history)
    table(out / "coverage.tsv", "lineage step A B C XY H68", coverage)
    table(out / "prices.tsv", "lineage family m d x origin price joins step key", details)
    table(out / "budget.tsv", "lineage budget method price best " + METRICS.split(" ", 1)[1], ledger)
    table(out / "audit-work.tsv", "metric count", sorted(e.work.items()))
    table(publish / "t18-founder-policies.tsv", "panel budget method " + METRICS,
          [[*keys, *(t[k] for k in METRICS.split())] for keys, t in sorted(totals.items())])
    table(publish / "t18-founder-legacy.tsv", "lineage stage address origin predict X Y XY YX two step in5", trials)
    table(publish / "t18-founder-abc.tsv", "lineage stage origin best " + " ".join(PATHS), motifs)
    table(publish / "t18-founder-direct.tsv", "lineage origin nni native active memory profitable rewired", profiles)


if __name__ == "__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("root", type=Path)
    p.add_argument("out", type=Path)
    p.add_argument("publish", type=Path)
    args = p.parse_args()
    grade(args.root, args.out, args.publish)
