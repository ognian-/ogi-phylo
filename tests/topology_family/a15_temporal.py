"""Founder-held-out action forecasting from two-step paid-menu complexes.

python3 -B tests/topology_family/a15_temporal.py RESULTS_ROOT OUT
"""
import argparse
import json
from collections import Counter, defaultdict
from hashlib import sha256
from itertools import combinations
from math import sqrt
from pathlib import Path
from random import Random
from statistics import fmean

from a15_temporal_witness import rows
from campaign import table
from optimal import check

PIN = "0d24ca8b38808062220173631417b5c158b5a0e9fc791cfd2b890c672d13665c"
SCHEDULES = ["early1", "early5", "late1", "late5"]
MODES = ["incidence", "boundary", "forward", "reverse", "shuffle-incidence", "shuffle-boundary", "shuffle-forward"]
DIRECT = ("lift firsts first_gain follow_count follow_gain follow_best reply_keys overlap reuse_mass "
          "new_potential root_change ambiguity novel").split()
PHYSICAL = ("joint_child gap_change changed_blocks gap2 log_growth_neutral log_growth_child").split()


def index(path):
    data = rows(path)
    result = {(x["case"], x["parent"]): x for x in data}
    check(len(result) == len(data), "duplicate action")
    return result


def authenticate(prior, held):
    temp = held / "temporal"
    files = [base / "temporal/fresh/parents.tsv" for base in (prior, held)]
    files += [base / f"temporal/fresh/{name}.tsv" for base in (prior, held) for name in ("arcs", "replies")]
    files += [base / "panel" / fname for base in (prior, held)
              for fname in ("fresh/actions/held/founders.json", "history.tsv")]
    files += [prior / "spectral/clock/history.tsv"]
    files += [temp / f"{n}.tsv" for n in ("prior", "features", "physical-prior", "physical",
                                          "predictions", "variant-forecasts")]
    check(sha256(b"".join(path.read_bytes() for path in files)).hexdigest() == PIN, "changed panels")
    names = [set(json.loads((base / "panel/fresh/actions/held/founders.json").read_bytes())["fresh"].values())
             for base in (prior, held)]
    check(len(set.union(*names)) == 128 and not names[0] & names[1], "repeated founders")


def shuffled(paths, seed):
    """Shuffle identity alone, preserving counts at each end and avoiding loops."""
    rng = Random(seed)
    labels = [r[2] for r in paths]
    for _ in range(5 * len(paths)):
        i, j = rng.randrange(len(paths)), rng.randrange(len(paths))
        if paths[i][1] != labels[j] and paths[j][1] != labels[i]:
            labels[i], labels[j] = labels[j], labels[i]
    return [(p, a, labels[i], gain, benefit) for i, (p, a, _, gain, benefit) in enumerate(paths)]


def kernel(paths, kind):
    """Sparse product on path occurrences. Repeated columns retain their mass."""
    if kind in ("forward", "reverse"):
        start, end = (1, 2) if kind == "forward" else (2, 1)
        degree = Counter(t[start] for t in paths)

        def propagate(signal):
            offer = defaultdict(float)
            for x, triple in zip(signal, paths, strict=True):
                offer[triple[start]] += x
            return [offer[t[end]] / max(1, degree[t[end]]) for t in paths]
        return propagate

    # The sign of each face follows the time order [parent, first, reply].
    faces = []
    for p, a, b, _, _ in paths:
        check(a != b, "zero-length response")
        if kind == "incidence":
            faces.append(((("root", p), 1), (("split", a), 1), (("split", b), 1)))
        else:
            check(kind == "boundary", "unknown operator")
            faces.append(((("leg", p, a), 1), (("leg", p, b), -1),
                          (("gap", min(a, b), max(a, b)), 1 if a < b else -1)))
    counts = Counter(j for col in faces for j, _ in col)
    coords = {v: i for i, v in enumerate(counts)}
    cells = [[(coords[v], sign, sign / (3*counts[v])) for v, sign in col] for col in faces]

    def product(signal):
        x = [0.] * len(counts)
        for value, col in zip(signal, cells, strict=True):
            for i, sign, _ in col:
                x[i] += sign * value
        return [sum(x[i] * w for i, _, w in col) for col in cells]
    return product


def spectral(paths, parents, seed):
    """Moments of transported gains, curvature and activity by first decision."""
    groups = defaultdict(list)
    for i, t in enumerate(paths):
        groups[t[0]].append(i)
    result = {p: {k: [] for k in MODES} for p in parents}
    signals = [[float(v) for _, _, _, _, v in paths],
               [float(v - u) for _, _, _, u, v in paths],
               [1.] * len(paths)]
    null = shuffled(paths, seed)
    for kind in MODES:
        transfer = kernel(null if kind.startswith("shuffle-") else paths, kind.removeprefix("shuffle-"))
        for initial in signals:
            values = initial
            for i in range(4):
                values = transfer(values)
                if i not in (0, 3):
                    continue
                for p in parents:
                    ix = groups[p]
                    mean = sum(values[j] for j in ix) / max(1, len(ix))
                    energy = sum(values[j]**2 for j in ix) / max(1, len(ix))
                    result[p][kind].extend([mean, sqrt(energy)])
    return result


def inputs(base, basic, physical):
    menu = base / "temporal/fresh"
    offers, stat, overlay = index(menu / "parents.tsv"), index(basic), index(physical)
    check(stat.keys() == overlay.keys() == offers.keys(), "changed menu")
    first = {}
    groups = defaultdict(list)
    for r in rows(menu / "arcs.tsv"):
        key = r["case"], r["parent"], int(r["split"])
        check(key not in first, "repeated first action")
        first[key] = int(r["gain"]), int(r["reply_count"])
    seen = Counter()
    for r in rows(menu / "replies.tsv"):
        c, p, a, b = r["case"], r["parent"], int(r["split"]), int(r["reply_split"])
        groups[c].append((p, a, b, first[c, p, a][0], int(r["reply_gain"])))
        seen[c, p, a] += 1
    check(all(seen[k] == n for k, (_, n) in first.items()), "incomplete replies")
    by_case = defaultdict(list)
    for c, p in offers:
        by_case[c].append(p)
    features = {}
    for c, parents in sorted(by_case.items()):
        paths = groups[c]
        info = spectral(paths, parents, 87097 + int(c.split("-")[-1]))
        check(len(paths) == len({row[:3] for row in paths}), "duplicated occurrence")
        for p in parents:
            r, o, q = stat[c, p], overlay[c, p], offers[c, p]
            check(r["price"] == q["price"] and int(q["replies"]) == sum(x[0] == p for x in paths),
                  "wrong preflight quote")
            entry = info[p]
            entry["direct"] = [float(r[k]) for k in DIRECT] + [float(o[k]) for k in PHYSICAL]
            entry["price"] = int(q["price"])
            entry["symmetry"] = r["symmetry"]
            features[c, p] = entry
    return features, offers


def dot(x, y):
    return sum(a * b for a, b in zip(x, y, strict=True))


def ridge(matrix, target, groups):
    """Fit within-founder differences. A unit group gets total weight one."""
    by_group = defaultdict(list)
    for i, g in enumerate(groups):
        by_group[g].append(i)
    x, y = [], []
    for ids in by_group.values():
        if len(ids) == 1:
            continue
        mu = [fmean(col) for col in zip(*(matrix[i] for i in ids), strict=True)]
        avg = fmean(target[i] for i in ids)
        scale = sqrt(len(ids))
        for i in ids:
            x.append([(a - b) / scale for a, b in zip(matrix[i], mu, strict=True)])
            y.append((target[i] - avg) / scale)
    n = len(matrix[0])
    if not x:
        return [0.] * n
    cols = list(zip(*x, strict=True))
    norms = [sqrt(dot(v, v)) for v in cols]
    norms = [a if a > 1e-8 else 1. for a in norms]
    z = [[v / t for v in col] for col, t in zip(cols, norms, strict=True)]
    # Standardized ridge. Positive definite, so no pivoting required.
    M = [[dot(a, b) + 0.25 * (i == j) for j, b in enumerate(z)] + [dot(a, y)] for i, a in enumerate(z)]
    for i, row in enumerate(M):
        pivot = row[i]
        check(pivot > 0, "ill-conditioned regression")
        M[i] = [s / pivot for s in row]
        for j in range(n):
            if i != j:
                M[j] = [v - M[j][i] * w for v, w in zip(M[j], M[i], strict=True)]
    return [v[-1] / t for v, t in zip(M, norms, strict=True)]


def fit(train, response, groups):
    """New modes preserve the fixed direct fit and try to explain its residual."""
    direct = [r["direct"] for r in train]
    coefs = ridge(direct, response, groups)
    residual = [y - dot(x, coefs) for x, y in zip(direct, response, strict=True)]
    extra = {m: ridge([r[m] for r in train], residual, groups) for m in MODES}

    def predict(r):
        first = dot(r["direct"], coefs)
        return {"direct": first, **{m: first + dot(r[m], extra[m]) for m in MODES}}
    return predict


def offers(base, lookup):
    records = [r for r in rows(base) if r["parent"].startswith("p") and r["parent"][1:].isdigit()]
    for r in records:
        x = lookup[r["case"], r["parent"]]
        check(r["arrival"] == r["quoted"] == x["price"] and r["work"] == r["work4"] and
              r["search4"] == r["score"] and r["neutral_sha"] == x["neutral_sha"] and
              r["child_sha"] == x["child_sha"], "mismatched admission")
    return records


def forecasts(prior, held, out):
    folder = held / "temporal"
    train, lookup = inputs(prior, folder / "prior.tsv", folder / "physical-prior.tsv")
    heldout, candidates = inputs(held, folder / "features.tsv", folder / "physical.tsv")
    groups = defaultdict(list)
    for key, r in heldout.items():
        groups[key[0], r["price"], r["symmetry"]].append(key)
    results = defaultdict(dict)
    for early in (False, True):
        sample = offers(prior / ("spectral/clock/history.tsv" if early else "panel/history.tsv"), lookup)
        check(len(sample) == (116 if early else 474), "foreign training exposure")
        predict = fit([train[r["case"], r["parent"]] for r in sample],
                      [int(r["quoted"]) - int(r["score"]) for r in sample],
                      [r["case"] for r in sample])
        models = {k: predict(r) for k, r in heldout.items()}
        for s in SCHEDULES:
            if s.startswith("early") != early:
                continue
            for keys in groups.values():
                for m in models[keys[0]]:
                    value = fmean(heldout[k]["price"] - models[k][m] for k in keys)
                    for key in keys:
                        results[s, *key][m] = round(value, 8)
    for file in ("predictions.tsv", "variant-forecasts.tsv"):
        for r in rows(folder / file):
            point = r["schedule"], r["case"], r["parent"]
            check(point in results and heldout[point[1:]]["price"] == int(r["arrival"]), "foreign forecast")
            results[point]["old-" + r["method"]] = float(r["search4"])
    # Preserve the archived direct forecasts. The identical residual offset
    # can also be added to them to check sensitivity to the baseline fit.
    for scores in results.values():
        for base in ("old-direct", "old-no-reply-direct", "old-physical-direct"):
            for kind in MODES:
                scores[base + "+" + kind] = round(scores[base] + scores[kind] - scores["direct"], 8)
    models = list(next(iter(results.values())))
    check(len(models) == 13 + 4*len(MODES) and len(results) == 468*4, "incomplete forecasts")
    table(out / "temporal-forecast.tsv", "schedule case parent " + " ".join(models),
          ([*key, *(results[key][m] for m in models)] for key in sorted(results)))
    return results, models, candidates


def checkpoint(r):
    score = int(r["before"])
    for i in range(5):
        if int(r[f"work{i}"]) > 64_000_000:
            break
        score = int(r[f"search{i}"])
    return score


def diagnostics(pred, truth):
    err = [x - y for x, y in zip(pred, truth, strict=True)]
    center = fmean(err)
    mse = fmean((x - center)**2 for x in err)
    votes = []
    for i, j in combinations(range(len(truth)), 2):
        if truth[i] != truth[j]:
            d = (truth[i] - truth[j]) * (pred[i] - pred[j])
            votes.append(1 if d > 0 else 0 if d < 0 else 0.5)
    return mse, fmean(votes) if votes else None


def grade(held, forecast, models, lookup, out):
    outcomes = offers(held / "panel/history.tsv", lookup)
    measured = defaultdict(dict)
    for r in outcomes:
        measured[r["schedule"], r["case"]][r["parent"]] = r
    check(len(outcomes) == 660 and len(measured) == 252, "missing outcomes")
    menus = defaultdict(list)
    for c, p in lookup:
        menus[c].append(p)
    scores, choices = [], []
    for s in SCHEDULES:
        for mode in models:
            totals = Counter()
            errors, rankings = [], []
            for c, parents in sorted(menus.items()):
                pool = measured[s, c]
                keys = sorted(pool)

                def choose(rule, subset):
                    return min(subset, key=lambda p: (forecast[s, c, p][rule], p))

                selected = choose(mode, keys)
                best_all = choose(mode, parents)
                direct = choose("direct", keys)
                paid = pool[selected]
                delta = int(pool[direct]["score"]) - int(paid["score"])
                regret = int(paid["score"]) - min(int(x["score"]) for x in pool.values())
                regret64 = checkpoint(paid) - min(checkpoint(x) for x in pool.values())
                totals["unsupported"] += best_all not in pool
                totals["regret"] += regret
                totals["cap64"] += regret64
                totals["work"] += int(paid["work"])
                totals["changed"] += direct != selected
                totals["win"] += delta > 0
                totals["loss"] += delta < 0
                totals["pairs"] += len(keys) >= 2
                mse, concordance = diagnostics([forecast[s, c, p][mode] for p in keys],
                                               [int(pool[p]["score"]) for p in keys])
                if len(keys) >= 2:
                    errors.append(mse)
                if concordance is not None:
                    rankings.append(concordance)
                choices.append([s, mode, c, len(keys), best_all, selected, direct, paid["score"], delta, regret,
                                regret64, paid["work"]])
            scores.append([s, mode, len(menus), totals["pairs"], len(rankings), totals["unsupported"],
                           totals["changed"], totals["win"], totals["loss"], totals["regret"], totals["cap64"],
                           totals["work"], round(sqrt(fmean(errors)), 6), round(fmean(rankings), 6)])
    table(out / "temporal-choices.tsv",
          "schedule method founder paid full_pick measured_pick direct_pick score vs_direct regret regret64 work",
          choices)
    table(out / "temporal-scores.tsv",
          "schedule method founders multi varying unsupported changed wins losses regret regret64 "
          "work within_rmse concordance", scores)


def controls():
    t = [("a", 1, 2, 1, 2), ("a", 2, 1, 2, 1)]
    check(kernel(t, "boundary")([1., 1.]) == [0., 0.], "reverse boundaries must cancel")
    check(kernel(t, "incidence")([1., 1.]) == [1., 1.], "wrong occurrence weights")
    check(kernel(t[:1], "forward")([1.]) == [0.], "invented continuation")
    check(kernel(t, "forward")([1., 2.]) == [2., 1.], "wrong orientation")
    check(abs(ridge([[1], [2], [4]], [3, 5, 9], [0, 0, 0])[0] - 1.6) < 1e-10, "ridge scaling")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("out", type=Path)
    args = parser.parse_args()
    args.out.mkdir(parents=True, exist_ok=True)
    controls()
    prior = args.source / "atg-reach.AOhb4FEy"
    held = args.source / "atg-memory.Vqv2L2c4"
    authenticate(prior, held)
    forecast, models, lookup = forecasts(prior, held, args.out)
    grade(held, forecast, models, lookup, args.out)


if __name__ == "__main__":
    main()
