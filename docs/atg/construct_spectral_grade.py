"""Measure chart residuals, paired proof movement and future saving separately."""

import argparse
from collections import defaultdict
from pathlib import Path

import geo_panel as ep
import numpy as np
from construct_spectral import ARMS, SEED
from construct_spectral_graph import MODELS
from frontier_actions import digest, read, require
from survive_predict import read_rows


def extract(path, keys):
    rows = read_rows(path)
    indexed = {tuple(r[k] for k in keys): r for r in rows}
    require(len(indexed) == len(rows), "duplicate labels")
    return indexed


def endpoint(value):
    return int(value) if value not in ("", None, "None", "NA") else None


def contrasts(values, pred, name, cap):
    for case, action, arm in values:
        if arm == "ordered":
            continue
        baseline = (case, action, "ordered")
        alt = (case, action, arm)
        x, y = values[baseline], values[alt]
        target = None if x is None or y is None else y - x
        yield {
            "target": name,
            "case": case,
            "candidate_id": action,
            "method": arm,
            "changed": int(
                pred[(*baseline, "direct")]["donor"] != pred[(*alt, "direct")]["donor"]
            ),
            "truth": target,
            "zero": 0,
            **{m: float(pred[(*alt, m)][f"shift_{cap}"]) for m in MODELS},
        }


def score(rows, name, models):
    by = defaultdict(list)
    for r in rows:
        if r["truth"] is not None:
            by[r["case"]].append([r[m] - r["truth"] for m in models])
    if not by:
        return {"target": name, "all": len(rows), "n": 0}
    errors = [np.array(by[k]) for k in sorted(by)]
    means = np.stack([np.square(e).mean(0) for e in errors])
    mse = means.mean(0)
    out = {
        "target": name,
        "all": len(rows),
        "n": sum(map(len, errors)),
        "founders": len(by),
        "positive": sum((r["truth"] or 0) > 0 for r in rows),
        "negative": sum((r["truth"] or 0) < 0 for r in rows),
        **{m: round(float(z), 9) for m, z in zip(models, mse, strict=True)},
    }
    rng = np.random.default_rng(SEED)
    for m in ("direct", "shuffle"):
        contrasts = means[:, models.index("spectral")] - means[:, models.index(m)]
        boot = rng.choice(contrasts, (5000, len(by))).mean(1)
        lo, hi = np.quantile(boot, [0.025, 0.975])
        out.update(
            {
                f"vs_{m}": round(float(contrasts.mean()), 9),
                f"lo_{m}": round(float(lo), 9),
                f"hi_{m}": round(float(hi), 9),
            }
        )
    return out


def evaluate(rows):
    results = []
    for target in dict.fromkeys(r["target"] for r in rows):
        entries = [r for r in rows if r["target"] == target]
        models = [m for m in ("zero", "two", *MODELS) if m in entries[0]]
        results.append(score(entries, target, models))
        if "changed" in entries[0]:
            results.append(
                score([r for r in entries if r["changed"]], target + "_changed", models)
            )
    return results


def admission(q, pred):
    path = q / "panel/admissions.tsv"
    launch = read(q / "panel/admit.json")
    lock = q / "spectral/freeze.json"
    require(launch[str(lock)] == digest(lock), "admission launch")
    actual = extract(path, ("case", "candidate_id", "mode"))
    values = {}
    for key in dict.fromkeys(k[:3] for k in pred):
        r = actual[key]
        receipt = Path(r["run"]).parent / "check.stdout"
        require(digest(receipt) == r["receipt"], "changed receipt")
        checked = read(receipt)
        cost = int(pred[(*key, "direct")]["cost"])
        require(
            cost == int(r["terminal"])
            and checked["best_checked"]["TOTAL"] == int(r["score"]),
            "different donor or score",
        )
        require(str(checked["proofs"]) == r["proofs"], "changed proof availability")
        values[key] = endpoint(r["floor"]) if int(r["proofs"]) else None
        if values[key] is not None:
            require(checked["lower_bound"] == values[key], "changed proof")
        yield {
            "target": "chart",
            "case": key[0],
            "candidate_id": key[1],
            "method": key[2],
            "truth": cost - int(r["score"]),
            **{m: int(pred[(*key, m)]["chart"]) for m in MODELS},
        }
    yield from contrasts(values, pred, "floor12", 12)


def policies(q, pred):
    folder = q / "policy" / str(SEED)
    path = folder / "history.tsv"
    launch = read(folder / "launch.json")["files"]
    lock = q / "spectral/freeze.json"
    require(launch[str(lock)] == digest(lock), "policy launch")
    actual = extract(path, ("case", "candidate_id", "method"))
    for key, r in actual.items():
        receipt = folder / key[0] / key[2] / "check.stdout"
        require(
            digest(receipt) == r["receipt"]
            and read(receipt)["best_checked"]["TOTAL"] == int(r["score"]),
            "policy receipt",
        )
        require(
            int(r["donor"]) == int(pred[(*key, "direct")]["cost"]),
            "different policy donor",
        )
        yield {
            "target": "future",
            "case": key[0],
            "candidate_id": key[1],
            "method": key[2],
            "truth": int(r["arrival"]) - int(r["score"]),
            "zero": 0,
            "extra": int(r["donor"]) - int(r["arrival"]),
            "two": int(pred[(*key, "direct")]["two"]),
            **{m: float(pred[(*key, m)]["future"]) for m in MODELS},
        }

    yield from contrasts(
        {k: endpoint(r["floor"]) for k, r in actual.items()}, pred, "joint3", 3
    )


def picks(rows, pred):
    out = []
    for case in sorted({r["case"] for r in rows}):
        f = {r["method"]: r for r in rows if r["case"] == case}
        require(set(f) == set(ARMS), "incomplete policy menu")
        action = f["ordered"]["candidate_id"]
        cost = {a: int(pred[case, action, a, "direct"]["cost"]) for a in ARMS}
        total = {a: cost[a] - f[a]["truth"] - f[a]["extra"] for a in ARMS}
        for m in ("zero", "two", *MODELS):
            winner = min(ARMS, key=lambda a: cost[a] - f[a][m])
            out.append(
                {
                    "case": case,
                    "candidate_id": action,
                    "model": m,
                    "choice": winner,
                    "score": total[winner],
                    "regret": total[winner] - min(total.values()),
                }
            )
    return out


def physical(q):
    root = q / "spectral"
    ep.require_pins(q, read(root / "launch.json"))
    observations = extract(root / "physical.tsv", ("case", "candidate_id", "shape"))
    used = set()
    rows = []
    for r in read(root / "nominations.json"):
        key = r["case"], r["candidate_id"], r["shape"]
        used.add(key)
        o = observations[key]
        receipt = root / "physical" / key[0] / key[2] / "check.stdout"
        require(
            o["receipt"] == digest(receipt)
            and r["cost"] == int(o["donor"])
            and r["selection"] in o["aliases"].split(","),
            "nomination mismatch",
        )
        rows.append({"model": r["selection"], **o})
    require(used == set(observations), "incomplete physical panel")
    return rows


def main(q, check):
    root = q / "spectral"
    freeze = read(root / "freeze.json")
    ep.require_pins(ep.SOURCE, freeze["source"])
    ep.require_pins(root, freeze["files"])
    ep.require_pins(q, freeze["inputs"])
    pred = extract(
        root / "predictions.tsv", ("case", "candidate_id", "method", "model")
    )
    require(
        len(pred) == len(ARMS) * len(MODELS) * freeze["menus"],
        "incomplete prediction panel",
    )
    files = [
        root / "freeze.json",
        Path(__file__),
        q / "panel/admissions.tsv",
        q / "panel/admit.json",
        q / f"policy/{SEED}/history.tsv",
        q / f"policy/{SEED}/launch.json",
        root / "physical.tsv",
        root / "launch.json",
    ]
    rows = [*admission(q, pred), *policies(q, pred)]
    scores = evaluate(rows)
    choices = picks([r for r in rows if r["target"] == "future"], pred)
    nominees = physical(q)

    def complete(data):
        keys = list(dict.fromkeys(k for r in data for k in r))
        return ep.tsv([{k: r.get(k) for k in keys} for r in data])

    outputs = {
        "observations.tsv": complete(rows),
        "scores.tsv": complete(scores),
        "choices.tsv": complete(choices),
        "nominees.tsv": complete(nominees),
    }
    outputs["check.json"] = ep.encode(
        {
            "inputs": {str(p): digest(p) for p in files},
            "files": {k: ep.sha(v) for k, v in outputs.items()},
        }
    )
    ep.publish(root / "grade", outputs, check)
    print(outputs["scores.tsv"].decode())


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    main(args.archive.resolve(), args.check)
