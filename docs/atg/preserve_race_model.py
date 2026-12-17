"""Payable margins for opening another prefix and retaining an already paid competitor."""

import json
from collections import defaultdict

import numpy as np
from frontier_actions import require
from memory_shared import _normalized, _weights, scores
from survive_predict import read_rows

ARMS = ("shared", "compensation", "none", "natural")
CAPS = (64, 128, 256, 512)
MODELS = ("linear", "residual", "shuffle")
METHODS = ("fixed", "price", *MODELS)
SEED = 7719322
CASES = tuple(f"test-{n:03}" for n in range(64))


def histories(root):
    rows = defaultdict(list)
    for r in read_rows(root / "panel/checkpoints.tsv"):
        if r["segment"] in ("step0", "step2", "tail4"):
            rows[r["case"], r["arm"], r["segment"]].append(
                (int(r["work"]), int(r["price"]))
            )
    return rows


def cost(h, c, arm, segment):
    return h[c, arm, segment][-1][0]


def settlement(h, c, limit, initial, order):
    value = initial
    for segment, a in order:
        for work, price in h[c, a, segment]:
            if work > limit:
                return value
            value = min(value, price)
        limit -= cost(h, c, a, segment)
    return value


def calendar(leader, second=""):
    return [(s, a) for s in ("step2", "tail4") for a in (leader, second) if a]


def priority(paid):
    return sorted(paid, key=lambda a: (paid[a]["score"], a))


def options(h, c, paid, room):
    first, *other = priority(paid)
    return {
        a: settlement(h, c, room, paid[first]["score"], calendar(first, a))
        for a in ("", *other)
    }


def label(h, c, all_rows, item):
    k = item["depth"]
    paid = {a: all_rows[c, a] for a in ARMS[:k]}
    target = item["arm"]
    leader = item["leader"]
    room = item["room"]
    base = options(h, c, paid, room)
    if item["action"] == "open":
        charge = cost(h, c, target, "step0")
        before = min(base.values())
        after = settlement(h, c, room, paid[leader]["score"], [("step0", target)])
        if charge <= room:
            paid[target] = all_rows[c, target]
            after = min(options(h, c, paid, room - charge).values())
    else:
        charge = sum(cost(h, c, a, "step2") for a in (leader, target))
        before = base[""]
        after = base[target]
    return before - after, charge, int(charge <= room), before, after


def slots(a):
    return np.array(
        [
            a["score"],
            a["j1"],
            a["j2"],
            a["strict"],
            a["sum_gain"],
            a["max_gain"],
            a["nodes"],
            a["edges"],
            np.log1p(a["work"]),
            np.log1p(a["verify_work"]),
            np.log1p(a["chart_work"]),
            np.std(a["blocks"]),
            max(a["blocks"]),
            a["paid"],
        ],
        float,
    )


def requests(c, paid, bootstrap, cap):
    # The only input dictionary for this step contains previously purchased arms.
    k = len(paid)
    require(tuple(paid) == ARMS[:k] and k >= 1, "purchase order")
    first, *others = priority(paid)
    bill = bootstrap + sum(a["work"] for a in paid.values())
    room = cap * 10**6 - bill
    if room < 0:
        return
    a = paid[first]
    avg = np.mean([x["work"] for x in paid.values()])
    side = slots(a)
    for action, t in ([("open", ARMS[k])] if k < 4 else []) + [
        ("retain", q) for q in others
    ]:
        b = paid.get(t, paid[others[0]] if others else a)
        gap = b["score"] - a["score"]
        projected = avg if action == "open" else a["work"] + b["work"]
        x = [
            *side,
            *list(slots(b) - side),
            k,
            np.log1p(room / 1e6),
            np.log1p(projected / 1e6),
            np.log1p(room / projected),
            float(room >= projected),
            np.log1p(gap),
            *(float(t == v) for v in ARMS),
            float(first == "shared"),
        ]
        yield {
            "case": c,
            "depth": k,
            "action": action,
            "arm": t,
            "leader": first,
            "cap": cap,
            "room": room,
            "gap": gap,
            "x": x,
        }


def domains(rows):
    for c in CASES:
        paid = {}
        for t in ARMS:
            if (c, t) not in rows:
                break
            paid[t] = rows[c, t]
            for cap in CAPS:
                yield from requests(c, paid, paid[t]["bootstrap"], cap)


def examples(root):
    old = {}
    for r in read_rows(root / "clock/features.tsv"):
        old[r["case"], r["arm"]] = {
            k: json.loads(v) for k, v in r.items() if k not in ("case", "arm")
        }
    h = histories(root)
    require(len(old) == 256 and len(h) == 768, "historical coverage")
    for (c, a), v in old.items():
        require(
            h[c, a, "step0"][-1] == (v["work"], v["score"]),
            "historical pricing mismatch",
        )
    out = []
    for item in domains(old):
        gain, work, afford, _, _ = label(h, item["case"], old, item)
        out.append({**item, "y": [gain, np.log1p(work / 1e6), afford]})
    return out


def predict(train, test):
    if not test:
        return {}
    n = len(train)
    groups = np.array([r["case"] for r in train])
    y = np.array([r["y"] for r in train], float)
    raw = np.array([r["x"] for r in train + test], float)
    direct = scores(raw[:n], y, raw, mode="direct", groups=groups)
    err = y - direct[:n]
    placebo = err.copy()
    rng = np.random.default_rng(SEED)
    for g in np.unique(groups):
        idx = np.flatnonzero(groups == g)
        placebo[idx] = err[rng.permutation(idx)]
    w, _ = _weights(n, None, groups)
    z = raw - w @ raw[:n]
    std = np.sqrt(w @ (z[:n] ** 2))
    z = np.clip(z / np.where(std > 1e-10, std, 1), -6, 6)
    z[:, std <= 1e-10] = 0
    inc = _normalized(raw, z, n, w)
    d = z.shape[1]
    i, j = np.triu_indices(d, 1)
    basis = np.column_stack([inc, z[:, i] * z[:, j] * np.sqrt(48 / (d * (d - 1)))])
    basis -= w @ basis[:n]
    both = np.column_stack([err, placebo])
    gram = basis[:n].T @ (w[:, None] * basis[:n])
    lam = max(1e-10, 0.1 * gram.trace() / (inc.shape[1] + 24))
    mu = w @ both
    residual = mu + basis[n:] @ np.linalg.solve(
        gram + lam * np.eye(len(gram)), basis[:n].T @ (w[:, None] * (both - mu))
    )
    return {
        "linear": direct[n:],
        "residual": direct[n:] + residual[:, :3],
        "shuffle": direct[n:] + residual[:, 3:],
    }


def apply(train, test):
    out = []
    for action in ("open", "retain"):
        items = [r for r in test if r["action"] == action]
        fit = predict([r for r in train if r["action"] == action], items)
        for m, values in fit.items():
            for sample, v in zip(items, values, strict=True):
                gain, logtime, p = map(float, v)
                work = 1e6 * np.expm1(np.clip(logtime, 0, 9))
                out.append(
                    {
                        **{k: v for k, v in sample.items() if k != "x"},
                        "method": m,
                        "gain": gain,
                        "work": float(work),
                        "p": min(1.0, max(0.0, p)),
                        "buy": int(gain > 0 and p >= 0.5 and work <= sample["room"]),
                    }
                )
    return out


def decide(rows, forecasts):
    lookup = {
        (r["case"], r["method"], r["cap"], r["depth"], r["arm"]): r for r in forecasts
    }
    for c in CASES:
        for m in METHODS:
            for cap in CAPS:
                paid = {}
                for k, arm in enumerate(ARMS):
                    if k:
                        if m == "fixed" and k >= 2:
                            break
                        if m in MODELS:
                            proposal = lookup.get((c, m, cap, k, arm))
                            if not proposal or not proposal["buy"]:
                                break
                    paid[arm] = rows[c, arm]
                first, *others = priority(paid)
                parent = ""
                if m == "fixed":
                    first, parent = ARMS[:2]
                elif m == "price":
                    parent = others[0]
                else:
                    best = 0
                    for a in others:
                        row = lookup.get((c, m, cap, len(paid), a))
                        if row and row["buy"] and row["gain"] > best:
                            best, parent = row["gain"], a
                yield {
                    "case": c,
                    "method": m,
                    "prefix": ",".join(paid),
                    "continuation": ",".join([first, parent] if parent else [first]),
                    "incumbent": first,
                    "parent": parent,
                    "cap": cap,
                }
