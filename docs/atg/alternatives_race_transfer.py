"""Exploratory gate swaps, matched older routes and residual term diagnostic. No refitting."""

import argparse
import json
from collections import defaultdict
from pathlib import Path

import frontier_trials as ft
import numpy as np
from alternatives_race_grade import interval, trace
from alternatives_race_model import ARMS, CASES, MODELS
from bundles_clock_data import Physical, state
from frontier_actions import digest, read, require, table
from preserve_fit import contrast, evaluate, load
from preserve_race_model import histories, priority, requests, settlement
from survive_predict import read_rows


def inputs(root):
    data = {
        (r["case"], r["arm"]): {
            k: json.loads(v) for k, v in r.items() if k not in ("case", "arm")
        }
        for r in read_rows(root / "race/features.tsv")
        if r["arm"] in ARMS
    }
    return data, histories(root)


def matched(old):
    # Only complete, already purchased trajectories. Each arm uses one contiguous run.
    bootstrap = {r["case"]: int(r["work"]) for r in read_rows(old / "panel/roster.tsv")}
    traces = defaultdict(list)
    paid = {}
    for c in CASES:
        routes = {}
        for policy in ("fixed", "price", "linear", "residual", "shuffle"):
            base = old / ("reserve-" + policy) / c
            calls = read_rows(base / "calls.tsv")
            for a in ARMS:
                if a in routes:
                    continue
                route = [q for q in calls if q["arm"] == a]
                if [x["step"] for x in route] == ["step0", "step2", "tail4"]:
                    routes[a] = base, route
        if set(routes) != set(ARMS):
            continue
        g = Physical(ft.data("literal-7719322/" + c))
        for a, (base, r) in routes.items():
            first = r[0]
            paid[c, a] = {**state(first, g, []), "bootstrap": bootstrap[c]}
            for row in read_rows(base / "publications.tsv"):
                if row["arm"] == a:
                    traces[c, a, row["step"]].append(
                        (int(row["work"]), int(row["price"]))
                    )
            for x in r:
                require(
                    traces[c, a, x["step"]][-1] == (int(x["work"]), int(x["score"])),
                    "reserve mark",
                )
    return paid, traces


def terms(model, raw):
    x = np.asarray(raw, float)
    scores = evaluate(model, x)
    z = contrast(x, model["center"], model["scale"], 6)
    require(z.shape[1] == 39, "unexpected basis")
    products = z[:, :, None] * z[:, None, :] * model["quadratic"][None, :, :, 0]

    def impact(idx):
        touched = np.isin(np.arange(39), idx)
        return products[:, touched[:, None] | touched[None, :]].sum(1)

    pair = products.sum((1, 2))
    inc = scores["residual"][:, 0] - scores["linear"][:, 0] - pair
    results = {name: q[:, 0] for name, q in scores.items()}
    results.update(
        {
            "incidence": scores["linear"][:, 0] + inc,
            "products": scores["linear"][:, 0] + pair,
            "omit_clock": scores["residual"][:, 0]
            - impact([8, 9, 10, 22, 23, 24, 29, 30, 31, 32]),
            "omit_swaps": scores["residual"][:, 0] - impact([3, 4, 5, 17, 18, 19]),
            "omit_blocks": scores["residual"][:, 0] - impact([11, 12, 25, 26]),
        }
    )
    checks = {
        m: np.column_stack([np.expm1(np.clip(q[:, 1], 0, 9)) * 1e6, q[:, 2]])
        for m, q in scores.items()
    }
    return results, checks


def choose(items, scores, name, clock, gate, paid, room):
    # Items are already sorted by the paid order. Use the same ties as the lock.
    value = 0
    answer = ""
    best = 0
    for i, r in enumerate(items):
        cost = paid[r["leader"]]["work"] + paid[r["arm"]]["work"]
        if gate == "repeat":
            ok = cost <= room
        elif gate == "prior":
            estimate, prob = clock[name][i]
            ok = estimate <= room and prob >= 0.5
        elif gate == "any":
            ok = True
        else:
            raise ValueError(gate)
        if ok and (scores[name][i] > best or (gate == "any" and not answer)):
            value = i + 1
            answer = r["arm"]
            best = scores[name][i]
    return answer, value


def routes(data, h, model, cohort):
    cases = sorted({c for c, _ in data})
    for c in cases:
        paid = {a: data[c, a] for a in ARMS}
        leader, *others = priority(paid)
        first = paid["shared"]
        room = 256000000 - first["bootstrap"]
        pre = settlement(h, c, room, first["start"], [("step0", a) for a in ARMS])
        room -= sum(r["work"] for r in paid.values())
        stats = {a: trace(h, c, room, paid[leader]["score"], leader, a) for a in others}
        solo = pre if room < 0 else stats[others[0]]["solo"]
        items = [
            x
            for x in requests(c, paid, first["bootstrap"], 256)
            if x["action"] == "retain"
        ]
        if items:
            require([r["arm"] for r in items] == others, "candidate order")
        values, clock = terms(
            model, [r["x"] for r in items] if items else np.zeros((1, 39))
        )
        for gate in ("prior", "repeat", "any"):
            for name in values if gate == "repeat" else MODELS:
                parent, place = choose(items, values, name, clock, gate, paid, room)
                net = stats[parent]["actual"] if parent else 0
                yield {
                    "cohort": cohort,
                    "case": c,
                    "gate": gate,
                    "model": name,
                    "funded": int(room >= 0),
                    "leader": leader,
                    "parent": parent,
                    "place": place,
                    "score": solo - net,
                    "net": net,
                    "extension": stats[parent]["extension"] if parent else 0,
                    "delay": stats[parent]["delay"] if parent else 0,
                }


def summarize(rows, cohort):
    design = defaultdict(dict)
    for r in rows:
        design[r["gate"], r["model"]][r["case"]] = r
    for (gate, m), cases in design.items():
        linear = design[gate, "linear"]
        paired = [(r, linear[c]) for c, r in cases.items()]
        changing = [(x, y) for x, y in paired if x["parent"] != y["parent"]]
        common = [(x, y) for x, y in changing if x["parent"] and y["parent"]]
        both = sum(x["net"] - y["net"] for x, y in common)
        d = [x["net"] - y["net"] for x, y in paired]
        boot = interval(d) if len(d) == 64 else None
        yield {
            "cohort": cohort,
            "gate": gate,
            "method": m,
            "n": len(d),
            "funded": sum(x["funded"] for x in cases.values()),
            "retained": sum(bool(x["parent"]) for x in cases.values()),
            "score": sum(x["score"] for x in cases.values()),
            "saving": sum(x["net"] for x in cases.values()),
            "changes": len(changing),
            "rank_switch": len(common),
            "ranking_gain": both,
            "abstention_gain": sum(d) - both,
            "total_vs_linear": sum(d),
            "lo": boot["lo"] if boot else "",
            "hi": boot["hi"] if boot else "",
        }


def study(v):
    old = v.parent / "atg-preserve.NpNf9xFy"
    profile = old / "fit/coefficients.npz"
    require(
        digest(profile) == read(old / "fit/audit.json")["model"], "unrecognized model"
    )
    model = load(profile)["retain"]
    past, history = inputs(old)
    current, future = inputs(v)
    reserve, held = matched(old)
    cases = set(reserve)
    history_subset = {k: x for k, x in past.items() if k in cases}
    result = []
    summary = []
    for name, data, obs in (
        ("prior", past, history),
        ("fresh", current, future),
        ("prior_subset", history_subset, history),
        ("reserve_subset", reserve, held),
    ):
        rows = list(routes(data, obs, model, name))
        summary.extend(summarize(rows, name))
        result.extend(rows)
    baseline = {(r["cohort"], r["gate"], r["method"]): r["score"] for r in summary}
    for ref in read_rows(old / "race/crossed.tsv"):
        if ref["cap"] == "256" and ref["opening"] == "3" and ref["retention"] in MODELS:
            require(
                baseline["prior", "prior", ref["retention"]] == int(ref["score"]),
                "prior discrepancy",
            )
    for ref in read_rows(v / "race/values.tsv"):
        m = ref["method"].split("-")[0]
        if ref["cap"] == "256" and ref["method"].endswith("-repeat") and m in MODELS:
            require(
                baseline["fresh", "repeat", m] == int(ref["score"]), "fresh discrepancy"
            )
    return {"transfer": summary, "transfer_rows": result}


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("v", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    root = args.v.resolve()
    for key, batch in study(root).items():
        target = root / "race" / f"{key}.tsv"
        table(target, batch, check=args.check or target.exists())
        print(key, len(batch))
