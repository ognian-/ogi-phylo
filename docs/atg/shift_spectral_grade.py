"""Grade pre-dispatch forecasts and separate post-lock conditional checks."""

import argparse
from collections import defaultdict
from pathlib import Path

import geo_panel as ep
import numpy as np
from construct_spectral_grade import endpoint, extract
from frontier_actions import digest, ledger, read, require
from shift_spectral import ARMS
from shift_spectral_data import SEED
from shift_spectral_graph import MODELS
from shift_spectral_late import CAP, METHODS, TARGETS, fit, target


def loss(rows, models):
    vals = defaultdict(list)
    for r in rows:
        if r["actual"] is not None:
            vals[r["case"]].append([r[m] - r["actual"] for m in models])
    if not vals:
        return {"available": 0}
    e = np.stack([np.square(vals[k]).mean(0) for k in sorted(vals)])
    result = {
        "available": sum(map(len, vals.values())),
        "founders": len(e),
        "positive": sum((r["actual"] or 0) > 0 for r in rows),
        "negative": sum((r["actual"] or 0) < 0 for r in rows),
        "observed": round(
            float(np.mean([r["actual"] for r in rows if r["actual"] is not None])), 8
        ),
    }
    result.update(
        {k: round(float(v), 9) for k, v in zip(models, e.mean(0), strict=True)}
    )
    rng = np.random.default_rng(SEED)
    for k in ("clock", "direct", "shuffle"):
        d = e[:, models.index("spectral")] - e[:, models.index(k)]
        lo, hi = np.quantile(rng.choice(d, (5000, len(d))).mean(1), [0.025, 0.975])
        result[f"lo_{k}"] = round(float(lo), 9)
        result[f"hi_{k}"] = round(float(hi), 9)
    return result


def all_scores(rows, models):
    groups = defaultdict(list)
    for r in rows:
        group = (r["arm"], r["stage"], r["target"])
        groups[group].append(r)
        if r["phase"] == "sealed":
            groups["all", *group[1:]].append(r)
    return [
        {"arm": a, "stage": s, "target": t, "total": len(v), **loss(v, models)}
        for (a, s, t), v in groups.items()
    ]


def decisions(rows):
    by = defaultdict(dict)
    for r in rows:
        if r["target"] in ("gain", "producer"):
            by[r["case"]][r["arm"], r["stage"], r["target"]] = r
    for case, data in sorted(by.items()):
        for cap in (None, CAP / 1e6):

            def actions(model, cap=cap, data=data):
                return [
                    (a, s)
                    for a in ARMS
                    for s in range(1, 5)
                    if (s == 4 if cap is None else data[a, s, "producer"][model] <= cap)
                ]

            def value(pair, model, data=data):
                a, s = pair
                return data[a, s, "gain"][model] if s else 0

            oracle = max(value(pair, "actual") for pair in actions("actual"))
            for m in MODELS:
                pair = max(actions(m), key=lambda p: value(p, m))
                a, s = pair
                funded = max(
                    [i for k, i in actions("actual") if k == a and i <= s] + [0]
                )
                achieved = value((a, funded), "actual")
                yield {
                    "case": case,
                    "budget": "8jobs" if cap is None else "50M",
                    "model": m,
                    "arm": a,
                    "planned": s,
                    "funded": funded,
                    "overrun": int(funded < s),
                    "predicted": value(pair, m),
                    "actual": achieved,
                    "oracle": oracle,
                    "regret": oracle - achieved,
                }


def grade(q, pred, history):
    rows = []
    jobs = []
    for (case, arm), r in sorted(history.items()):
        key = {m: pred[case, arm, m] for m in MODELS}
        require(
            all(p["admission"] == r["arrival"] for p in key.values()), "wrong admission"
        )
        run = Path(r["ledger"]).parent
        receipt = run.parent / "check.stdout"
        require(
            digest(receipt) == r["receipt"]
            and digest(run.parent / "terminal/verify.stdout") == r["verification_sha"],
            "unverified outcome",
        )
        require(
            int(r["jobs"]) == 8
            and int(r["score"]) == read(receipt)["best_checked"]["TOTAL"],
            "incomplete outcome",
        )
        calls = 0
        count = 0
        for s in range(1, 5):
            part = run / f"search-{s - 1:06}"
            batch = [j for j in ledger(part) if j["event"] == "enrichment-job"]
            require(len(batch) == 2, "incomplete pair")
            prices = [j["input_TOTAL"] for j in batch] + [int(r[f"search{s}"])]
            for j, e in enumerate(batch):
                kind = e["kind"] + str(e["depth"])
                hit = kind == "paths3"
                novel = kind in ("regional0", "paid2", "repair2") or (
                    hit and (arm != "ordinary" or calls)
                )
                calls += hit
                count += bool(novel)
                jobs.append(
                    {
                        "case": case,
                        "arm": arm,
                        "job": 2 * s - 1 + j,
                        "kind": kind,
                        "gain": prices[j] - prices[j + 1],
                        "work": e["work"],
                        "call": calls,
                        "unsupported": int(bool(novel)),
                    }
                )
            values = {
                "gain": int(r["arrival"]) - prices[-1],
                "producer": int(r[f"producer{s}"]),
                "paths": calls,
                "unsupported": count,
            }
            if s == 4:
                for code, k in (("live", "best_lower"), ("terminal", "terminal_lower")):
                    x, y = endpoint(r["floor"]), endpoint(r[k])
                    values[code] = None if x is None or y is None else y - x
            for k, v in values.items():
                col = f"{k}{s}" if k not in ("live", "terminal") else "proof"
                scale = 1e6 if k == "producer" else 1
                rows.append(
                    {
                        "phase": "sealed",
                        "case": case,
                        "arm": arm,
                        "stage": s,
                        "target": k,
                        "actual": v / scale if v is not None else None,
                        "zero": 0,
                        **{m: float(key[m][col]) / scale for m in MODELS},
                    }
                )
        require(calls == int(r["paths"]), "wrong path count")
    return rows, jobs


def conditional(root, history):
    data = read(root / "conditional.json")
    ep.require_pins(root, data["inputs"])
    require(
        data["script"] == digest(Path(__file__).with_name("shift_spectral_late.py")),
        "late script",
    )
    for item in data["fresh"]:
        path = Path(history[item["case"], item["arm"]]["ledger"]).parent
        item["y"] = target(path, item["score"], item["spent"])
    for item in data["fresh"]:
        arm = item["arm"]
        case = item["case"]
        if arm == "ordinary":
            prices = item["pred"]
        else:
            train = [r for r in data["fresh"] if r["arm"] == arm and r["case"] != case]
            prices = {m: fit(train, item, m) for m in METHODS}
        for i, k in enumerate(TARGETS):
            yield {
                "phase": "historical" if arm == "ordinary" else "crossfit",
                "case": case,
                "arm": arm,
                "stage": 1,
                "cursor": item["cursor"],
                "spent": item["spent"],
                "recent": item["recent"],
                "calls": item["paths"],
                "target": k,
                "actual": item["y"][i],
                "zero": 0,
                **{m: prices[m][i] for m in METHODS},
            }


def support(root, late):
    """Descriptive split after seeing conditional results. No threshold fitting."""
    data = read(root / "conditional.json")
    observed = {
        r["case"]: r for r in late if r["target"] == "paths" and r["arm"] == "ordinary"
    }
    groups = defaultdict(list)
    for r in data["training"] + data["fresh"]:
        if r["arm"] != "ordinary":
            continue
        moves = r["x"]["direct"][-6]
        truth = observed[r["case"]]["actual"] if r["seed"] == SEED else r["y"][2]
        for band in ("all", "at_most_one" if moves <= 1 else "above_one"):
            groups[r["seed"], r["cursor"], band].append(truth)
    for (seed, cursor, band), labels in sorted(groups.items()):
        row = {
            "seed": seed,
            "cursor": cursor,
            "support": band,
            "founders": len(labels),
            "paths": sum(labels),
        }
        if seed == SEED and band == "all":
            outcomes = [r for r in observed.values() if r["cursor"] == cursor]
            row.update(
                {
                    m: round(
                        float(np.mean([(r[m] - r["actual"]) ** 2 for r in outcomes])), 8
                    )
                    for m in METHODS
                }
            )
        yield {**row, **{m: row.get(m) for m in METHODS}}


def calls(jobs):
    groups = defaultdict(list)
    for row in jobs:
        if row["kind"] == "paths3":
            groups[row["arm"], row["call"]].append(row)
    for (arm, n), group in sorted(groups.items()):
        yield {
            "arm": arm,
            "call": n,
            "visits": len(group),
            "strict": sum(j["gain"] > 0 for j in group),
            "gain": sum(j["gain"] for j in group),
            "work": sum(j["work"] for j in group),
        }


def main(q, check):
    root = q / "spectral"
    freeze = read(root / "freeze.json")
    ep.require_pins(ep.SOURCE, freeze["source"])
    ep.require_pins(root, freeze["inputs"])
    ep.require_pins(root, freeze["files"])
    launch = q / "policy/launch.json"
    require(
        read(launch)["files"][str(root / "freeze.json")]
        == digest(root / "freeze.json"),
        "dispatch",
    )
    path = q / "policy/history.tsv"
    pred = extract(root / "predictions.tsv", ("case", "method", "model"))
    history = extract(path, ("case", "method"))
    require(len(history) == 256 and len(pred) == 1280, "coverage")
    rows, jobs = grade(q, pred, history)
    late = list(conditional(root, history))
    results = {
        "observed": rows,
        "support": list(support(root, late)),
        "calls": list(calls(jobs)),
        "jobs": jobs,
        "scores": all_scores(rows, ("zero", *MODELS)),
        "choices": list(decisions(rows)),
        "conditional": late,
        "late": all_scores(late, ("zero", *METHODS)),
    }
    files = [
        root / "freeze.json",
        root / "conditional.json",
        launch,
        path,
        Path(__file__),
        Path(__file__).with_name("construct_spectral_grade.py"),
    ]
    out = {name + ".tsv": ep.tsv(values) for name, values in results.items()}
    out["check.json"] = ep.encode(
        {
            "inputs": {str(p): digest(p) for p in files},
            "files": {k: ep.sha(v) for k, v in out.items()},
        }
    )
    ep.publish(root / "grade", out, check)
    print(ep.sha(out["check.json"]))
    for s in results["scores"]:
        if s["stage"] == 4 and (s["arm"] == "all" or s["target"] == "gain"):
            print(*(s[k] for k in ("arm", "target", "available", "observed", *MODELS)))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    main(args.archive.resolve(), args.check)
