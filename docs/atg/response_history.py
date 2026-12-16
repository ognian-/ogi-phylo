"""Predict whether to retain a partner, then select among current price ties.

Only completed transitions supply labels. A training run on previously known
paths freezes all model choices before any new path is graded. At each step
the driver writes predictions to disk before reading the destination chart.
"""

import argparse
import json
from collections import defaultdict
from pathlib import Path

import numpy as np
from d1_contacts import ARCHIVE, digest
from diverge_natural import PIN, read
from flow_natural import Frame, dump, price
from qualify_joint import require, table
from response_history_frames import PATHS, pins
from scipy.special import expit

TRAIN = [
    ("H", "FH", "FHB"),
    ("H", "HB", "FHB"),
    ("HB", "FHB", "FHBX"),
    ("FHB", "FHBX", "FHBXY"),
]
METHOD = (
    "direct",
    "partners",
    "available",
    "ids",
    "ids_shuffle",
    "old",
    "raw",
    "spectral",
    "spectral_shuffle",
)
PENALTY = 0.05
RULE = {
    "act": "p(any strict post-arrival benefit over retaining only the anchor) > 0.5",
    "choice": "highest centered ridge estimate of relative partner gain",
    "primary": "Brier of act probabilities and expected number of beneficial partner choices at 25% of menus, rounded up per transition",
    "ties": "uniform among equal scores after rounding to 9 places",
    "updates": "frozen archive and separately expanding window, observing within-lane outcomes only after their arrival",
}


def project(previous, current, shuffled=False):
    """Align the two edge sets by exact named identities, never by chart ordinals."""
    marks = sorted(current.degree, key=current.edges.__getitem__)
    index = {x: i for i, x in enumerate(marks)}
    roots = sorted(current.rows)
    matched = [previous.keys.get(current.edges[m]) for m in marks]
    available = np.array([v is not None for v in matched])
    active = np.array([v in previous.degree for v in matched])
    if shuffled:
        groups = defaultdict(list)
        for i, m in enumerate(marks):
            if available[i]:
                groups[current.edges[m][0]].append(i)
        gen = np.random.default_rng(551900)
        for rows in groups.values():
            before = [matched[j] for j in rows]
            for i, j in zip(rows, gen.permutation(len(rows)), strict=True):
                matched[i] = before[j]
        active = np.array([v in previous.degree for v in matched])
    n = len(marks)
    if not n:
        return {}
    old_index = {v: i for i, v in enumerate(matched) if v is not None}
    now = np.zeros((len(roots), n, n), dtype=bool)
    past = np.zeros_like(now)
    for k, r in enumerate(roots):
        for edge in current.rows[r]:
            if len(edge) == 2:
                i, j = map(index.get, edge)
                now[k, i, j] = now[k, j, i] = True
        for edge in previous.rows.get(r, {}):
            if len(edge) == 2 and all(u in old_index for u in edge):
                i, j = map(old_index.get, edge)
                past[k, i, j] = past[k, j, i] = True
    same = np.array([r in previous.rows for r in roots])[:, None, None]
    common = same & available[None, None, :] & available[None, :, None]
    require(not (past & ~common).any(), "prior edge across missing cell")
    delta = (now.astype(int) - past) * common
    layers = np.concatenate((past, now, delta), axis=0)
    x = layers.transpose(1, 0, 2).reshape(n, -1).astype(float)
    gram = x @ x.T
    gram /= np.trace(gram) / n
    spectral = np.linalg.solve(np.eye(n) + gram, gram)
    require(np.allclose(spectral, spectral.T), "asymmetric filter")
    mask = now.any(axis=0)
    old_mask = past.any(axis=0)
    gains = np.array([current.g1.get(m, 0) for m in marks], float)
    raw = readouts(gram, gains)
    filtered = readouts(spectral, gains)
    data = {}
    for pair in sorted(current.strict):
        for a, b in (pair, pair[::-1]):
            i, j = index[a], index[b]
            keys = np.where(now[:, i, j])[0]
            direct = [current.g1.get(a, 0), current.g1.get(b, 0)]
            slack, lifted, gain = [], [], []
            for k in keys:
                r = current.rows[roots[k]]
                slack.append(min(20, r[pair] - current.base))
                lifted.append(min(r.get((a,), r[()]), r.get((b,), r[()])) - r[pair])
                gain.append(r[()] - r[pair])
            immediate = current.base - min(
                price(r, pair) for r in current.rows.values()
            )
            direct += [
                immediate,
                immediate - direct[0],
                len(keys),
                min(slack),
                np.mean(slack),
                max(lifted),
                max(gain),
            ]
            neighbors = mask[i] & mask[j]
            partners = direct + [
                mask[i].sum(),
                mask[j].sum(),
                neighbors.sum(),
                (now[:, i] & now[:, j]).sum(),
            ]
            known = partners + [
                available[i],
                available[j],
                (mask[i] & available).sum(),
                (mask[j] & available).sum(),
                (neighbors & available).sum(),
            ]
            ids = known + [
                active[i],
                active[j],
                (mask[i] & active).sum(),
                (mask[j] & active).sum(),
                (neighbors & active).sum(),
            ]
            full = ids + [
                old_mask[i].sum(),
                old_mask[j].sum(),
                (mask[i] & old_mask[i]).sum(),
                (mask[j] & old_mask[j]).sum(),
                past[:, i, j].sum(),
                (past[:, i, j] & now[:, i, j]).sum(),
                (delta[:, i, j] > 0).sum(),
                (delta[:, i, j] < 0).sum(),
            ]
            if shuffled:
                features = {
                    "ids_shuffle": ids,
                    "spectral_shuffle": full + filtered(i, j),
                }
            else:
                features = {
                    "direct": direct,
                    "partners": partners,
                    "available": known,
                    "ids": ids,
                    "old": full,
                    "raw": full + raw(i, j),
                    "spectral": full + filtered(i, j),
                }
            data[a, immediate, b] = {
                k: np.round(np.array(v, float), 10) for k, v in features.items()
            }
    return data


def readouts(operator, gains):
    """Contact leverage, overlap and flow of current singleton advantages."""
    spread = (operator - np.diag(np.diag(operator))) @ (gains - np.mean(gains))

    def vector(i, j):
        return [operator[i, i], operator[j, j], operator[i, j], spread[i], spread[j]]

    return vector


def menus(before, current):
    rows = project(before, current)
    null = project(before, current, True)
    result = defaultdict(list)
    for (a, v, b), features in sorted(rows.items()):
        other = null[a, v, b]
        require(
            np.array_equal(
                features["available"],
                other["ids_shuffle"][: len(features["available"])],
            ),
            "availability changed",
        )
        result[a, v].append((b, {**features, **other}))
    return result


def opportunity(current, nxt, a, b):
    # A formerly missing edge installed by the donor is already in both
    # counterfactuals. A genuinely unknown future endpoint aborts this comparison.
    def remap(i):
        key = current.edges[i]
        require(key in nxt.keys or key in nxt.installed, "unavailable future endpoint")
        return nxt.keys.get(key)

    i, j = remap(a), remap(b)

    def cost(marks):
        q = tuple(v for v in marks if v is not None)
        return min(price(row, q) for row in nxt.rows.values())

    gain = cost([i]) - cost([i, j])
    require(gain >= 0, "optional contact lost")
    return gain, int(i is None) + int(j is None)


def design(groups, method):
    features = [np.stack([f[method] for b, f in rows]) for rows in groups.values()]
    gate = np.stack([np.r_[np.log1p(len(x)), x.mean(0), x.max(0)] for x in features])
    # Center every set of tied action scores about its own mean.
    choice = np.vstack([v - v.mean(0) for v in features])
    return gate, choice


def answers(groups, current, nxt):
    return [
        np.array([opportunity(current, nxt, a, b)[0] for b, f in rows], float)
        for (a, v), rows in groups.items()
    ]


def fit(x, y, w, kind):
    """Each training transition has equal weight and each menu equal within it."""
    w = w / w.sum()
    mean = w @ x
    sd = np.sqrt(w @ (x - mean) ** 2)
    x = (x - mean) / np.maximum(sd, 0.1)
    if kind == "gate":
        x = np.column_stack((np.ones(len(x)), x))
        ridge = PENALTY * np.eye(x.shape[1])
        ridge[0, 0] = 0
        coef = np.zeros(x.shape[1])
        for _ in range(60):
            p = expit(x @ coef)
            h = x.T @ ((w * p * (1 - p))[:, None] * x) + ridge
            step = np.linalg.solve(h, x.T @ (w * (y - p)) - ridge @ coef)
            coef += step
            if np.max(np.abs(step)) < 1e-8:
                break
        require(np.max(np.abs(step)) < 1e-8, "gate convergence")
        return lambda z: expit(coef[0] + ((z - mean) / np.maximum(sd, 0.1)) @ coef[1:])
    coef = np.linalg.solve(
        x.T @ (w[:, None] * x) + PENALTY * np.eye(x.shape[1]), x.T @ (w * y)
    )
    return lambda z: ((z - mean) / np.maximum(sd, 0.1)) @ coef


def model(train, method):
    gates, choices, a, b, w, r = [], [], [], [], [], []
    for x, y in train:
        gate, choice = design(x, method)
        gates.append(gate)
        choices.append(choice)
        a.extend([v.max() > 0 for v in y])
        b.extend([v - v.mean() for v in y])
        w.extend([1 / len(x)] * len(x))
        r.extend([np.full(len(v), 1 / (len(x) * len(v))) for v in y])
    return (
        fit(np.vstack(gates), np.array(a, float), np.array(w), "gate"),
        fit(np.vstack(choices), np.concatenate(b), np.concatenate(r), "choice"),
    )


def predict(train, groups):
    scores = {}
    for method in METHOD:
        gate, choice = model(train, method)
        g, c = design(groups, method)
        starts = np.cumsum([len(x) for x in groups.values()])[:-1]
        scores[method] = list(
            zip(
                np.round(gate(g), 9),
                np.split(np.round(choice(c), 9), starts),
                strict=True,
            )
        )
    return scores


def uniform_top(values, k):
    values = np.asarray(values)
    require(1 <= k <= len(values), "invalid quota")
    cutoff = np.sort(values)[-k]
    chosen = (values > cutoff).astype(float)
    chosen += (values == cutoff) * ((k - chosen.sum()) / np.sum(values == cutoff))
    require(abs(chosen.sum() - k) < 1e-8, "quota mismatch")
    return chosen


def policies(groups, forecasts):
    # The current-price rule takes a strict improvement, breaking current
    # price ties uniformly. The hindsight comparator is computed only in grade.
    gain = np.array([v - rows[0][1]["direct"][0] for (a, v), rows in groups.items()])
    flat = [np.zeros(len(rows)) for rows in groups.values()]
    yield "current", gain, (gain > 0).astype(float), flat
    yield "all", np.ones(len(groups)), np.ones(len(groups)), flat
    for name, pred in forecasts.items():
        prob, choice = zip(*pred, strict=True)
        yield name, np.array(prob), np.array(prob), choice
    # Isolate gate changes and conditional choice changes.
    for name in ("ids", "spectral"):
        gp, _ = zip(*forecasts["partners"], strict=True)
        hg, hc = zip(*forecasts[name], strict=True)
        _, cp = zip(*forecasts["partners"], strict=True)
        yield name + "_gate", np.array(hg), np.array(hg), cp
        yield name + "_choice", np.array(gp), np.array(gp), hc


def evaluate(tag, groups, forecasts, answers):
    truth = np.array([v.max() for v in answers])
    useful = (truth > 0).astype(float)
    k = (len(truth) + 3) // 4
    price_ties = sum(len(v) > 1 for v in answers)
    differing = sum(v.max() != v.min() for v in answers)
    for name, priority, prob, choice in policies(groups, forecasts):
        selected, hit = [], []
        for z, y in zip(choice, answers, strict=True):
            ties = uniform_top(z, 1)
            selected.append(ties @ y)
            hit.append(ties @ (y > 0))
        quota = uniform_top(priority, k)
        act = (prob > 0.5).astype(float)
        yield dict(
            tag,
            method=name,
            menus=len(truth),
            positive=int(useful.sum()),
            ties=price_ties,
            variable=differing,
            brier_sum=float(np.sum((useful - prob) ** 2)),
            admit=int(act.sum()),
            admit_useful=int(act @ useful),
            admit_hit=act @ hit,
            admit_gain=act @ selected,
            quota=k,
            quota_useful=quota @ useful,
            quota_hit=quota @ hit,
            quota_gain=quota @ selected,
            always_hit=sum(hit),
            always_gain=sum(selected),
            oracle_gain=truth.sum(),
            quota_oracle=np.sort(truth)[-k:].sum(),
        )


def training():
    base = ARCHIVE / "atg-flow.32u9r9gL/natural"
    require(digest(base / "SHA256SUMS") == PIN, "changed training archive")
    known = {
        n: h
        for h, n in (
            line.split("  ", 1)
            for line in (base / "SHA256SUMS").read_text().splitlines()
        )
    }
    frames = {
        k: Frame(json.loads(read(base, k + ".json", known)))
        for k in sorted({k for t in TRAIN for k in t})
    }
    for a, b, c in TRAIN:
        x = menus(frames[a], frames[b])
        yield x, answers(x, frames[b], frames[c])


def lock():
    data = list(training())
    # Exercise all fits on the known training archive only.
    predict(data, data[-1][0])
    fixed = {
        p.name: digest(p)
        for p in (
            Path(__file__),
            Path(__file__).with_name("response_history_frames.py"),
        )
    }
    return {
        "models": METHOD,
        "penalty": PENALTY,
        "rule": RULE,
        "training": TRAIN,
        "test": PATHS,
        "training_sizes": [len(x) for x, y in data],
        "code": fixed,
        "archive": PIN,
    }


def record(out, lane, t, groups, scores):
    rows = []
    for j, ((a, v), set_) in enumerate(groups.items()):
        rows.append(
            {
                "anchor": a,
                "price": v,
                "marks": [b for b, f in set_],
                "predicted": {
                    m: [p[j][0], p[j][1].tolist()] for m, p in scores.items()
                },
            }
        )
    dump(out / f"{lane}{t}.json", rows)


def grade(base, report):
    require(
        json.loads((base / "lock.json").read_text()) == json.loads(json.dumps(lock())),
        "driver changed after lock",
    )
    report.mkdir()
    data = list(training())
    records = []
    coverage = []
    for lane, arrivals in PATHS.items():

        def load(t, lane=lane):
            path = base / "frames" / lane / f"{lane}{t}.json"
            d = json.loads(path.read_text())
            require(
                d["inputs"] == pins(lane, t) and d["name"] == f"{lane}{t}",
                "changed exposure",
            )
            return Frame(d)

        before, now = load(0), load(1)
        running = list(data)
        for t in range(1, len(arrivals)):
            x = menus(before, now)
            require(len(x) > 0, "no candidate pairs on this path")
            scores = {}
            for name, train in [("frozen", data), ("rolling", running)]:
                scores[name] = predict(train, x)
                record(report, lane + name, t, x, scores[name])
            nxt = load(t + 1)
            y = answers(x, now, nxt)
            tag = {"lane": lane, "step": t, "arrival": arrivals[t]}
            for name, s in scores.items():
                records.extend(evaluate(dict(tag, fit=name), x, s, y))
            truth = []
            for ((a, v), rows), g in zip(x.items(), y, strict=True):
                for (b, f), z in zip(rows, g, strict=True):
                    value, installed = opportunity(now, nxt, a, b)
                    require(value == z, "inconsistent label")
                    truth.append(
                        {
                            "anchor": a,
                            "price": v,
                            "partner": b,
                            "known_anchor": int(now.edges[a] in before.keys),
                            "known_partner": int(now.edges[b] in before.keys),
                            "active_anchor": int(
                                before.keys.get(now.edges[a]) in before.degree
                            ),
                            "active_partner": int(
                                before.keys.get(now.edges[b]) in before.degree
                            ),
                            "installed": installed,
                            "gain": value,
                        }
                    )
            table(report / f"{lane}{t}.tsv", truth)
            coverage.append(
                dict(
                    tag,
                    current=now.base,
                    following=nxt.base,
                    offers=len(truth),
                    menus=len(x),
                    installed=sum(row["installed"] > 0 for row in truth),
                    unknown=sum(
                        not (row["known_anchor"] and row["known_partner"])
                        for row in truth
                    ),
                    active=sum(
                        row["active_anchor"] and row["active_partner"] for row in truth
                    ),
                    helpful=sum(row["gain"] > 0 for row in truth),
                )
            )
            running.append((x, y))
            before, now = now, nxt
    table(report / "coverage.tsv", coverage)
    table(report / "results.tsv", records)
    summary = []
    for name in ("frozen", "rolling"):
        for lane in ["all", *PATHS]:
            for method in sorted({row["method"] for row in records}):
                rows = [
                    r
                    for r in records
                    if r["method"] == method
                    and r["fit"] == name
                    and lane in ["all", r["lane"]]
                ]
                vals = {k: sum(r[k] for r in rows) for k in list(rows[0])[5:]}
                vals["brier"] = vals["brier_sum"] / vals["menus"]
                summary.append(dict(fit=name, lane=lane, method=method, **vals))
    table(report / "summary.tsv", summary)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    parser.add_argument("--report", type=Path)
    parser.add_argument("--lock", action="store_true")
    args = parser.parse_args()
    if args.lock:
        dest = args.archive / "lock.json"
        dump(dest, lock())
        print(digest(dest))
    else:
        grade(args.archive, args.report or args.archive / "report")


if __name__ == "__main__":
    main()
