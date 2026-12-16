"""Price and choose limited paths schedules at a frozen exchange rate."""

import argparse
from pathlib import Path

import geo_panel as ep
import numpy as np
from frontier_actions import digest, read, require
from phase_tie_repair import snapshot
from shift_spectral_data import capture
from shift_spectral_graph import MODELS
from survive_predict import read_rows

SEED = 7719315
ARMS = ("one", "five", "ordinary")
CAP = 64_000_000
RATE = 5_000_000
LABELS = ("gain", "work", "paths_work", "utility", "affordable")


def acquisition(q, pins):
    a = q / "panel/snapshots.tsv"
    b = q / "policy/roster.tsv"
    pins.update({str(f): digest(f) for f in (a, b)})
    hold = {r["case"]: r for r in read_rows(a)}
    result = {}
    for r in read_rows(b):
        case = r["case"]
        prefix = hold[case]
        require(
            r["candidate_id"] == prefix["candidate_id"] == "hold"
            and r.get("acquisition_work", prefix["work"]) == prefix["work"],
            "prefix",
        )
        result[case] = {
            "admission": int(r["admission"]),
            "hold": int(prefix["job4"]),
            "paid": int(prefix["work"]),
            "wide": int(r["work"]),
            "snapshot": r["snapshot"],
        }
    require(len(result) == len(hold) == 64, "coverage")
    return result


def labels(entry, r):
    price = entry["admission"]
    gain = price - int(r["score"])
    work = int(r["work"])
    spent = entry["paid"] + entry["wide"]
    require(
        price == int(r["arrival"]) and int(r["jobs"]) == 8 and entry["paid"] <= CAP,
        "arm input or acquisition cap",
    )
    best = entry["hold"]
    if spent <= CAP:
        best = price
        for i in range(5):
            if spent + int(r[f"work{i}"]) <= CAP:
                best = int(r[f"search{i}"])
    return [
        gain,
        work / 1e6,
        int(r["paths_work"]) / 1e6,
        gain - work / RATE,
        price - best,
    ]


def covariates(entry, item, m):
    require(item["score"] == entry["admission"], "price")
    if m == "clock":
        return []
    return [
        entry["admission"],
        entry["paid"] / 1e6,
        entry["wide"] / 1e6,
        *item["features"][m],
    ]


def ridge(x, y):
    x = np.array(x, float)
    y = np.array(y, float)
    mu = x.mean(0)
    sigma = x.std(0)
    sigma[sigma < 1e-8] = 1
    z = (x - mu) / sigma
    b = np.linalg.solve(z.T @ z + 25 * np.eye(z.shape[1]), z.T @ (y - y.mean(0)))
    slopes = b / sigma[:, None]
    return np.vstack([y.mean(0) - mu @ slopes, slopes]).round(12).tolist()


def fit(q, pins):
    entries = acquisition(q, pins)
    sf = q / "spectral/features.json"
    h = q / "policy/history.tsv"
    curve = q / "policy/curve/history.tsv"
    pins.update({str(f): digest(f) for f in (sf, h, curve)})
    geo = {r["case"]: r for r in read(sf)["held"]}
    controls = [r for r in read_rows(h) if r["method"] == "ordinary"]
    controls.extend(r for r in read_rows(curve) if r["method"] in ("one", "five"))
    outcomes = {
        (r["case"], r["method"]): labels(entries[r["case"]], r) for r in controls
    }
    require(len(outcomes) == len(controls) == 192, "incomplete training")
    return {
        m: {
            a: ridge(
                [covariates(e, geo[k], m) for k, e in entries.items()],
                [outcomes[k, a] for k in entries],
            )
            for a in ARMS
        }
        for m in MODELS
    }


def binary(t):
    return isinstance(t, str) or len(t) == 2 and all(binary(child) for child in t)


def forecast(q, beta, pins):
    rows = []
    for case, e in acquisition(q, pins).items():
        checkpoint = Path(e["snapshot"])
        file = checkpoint / "witness.pb"
        pins[str(file)] = digest(file)
        t, _, cost = snapshot(file)
        require(cost == e["admission"], "checkpoint")
        supported = binary(t)
        item = (
            capture(pins, checkpoint.parent, checkpoint, SEED, case)
            if supported
            else {"score": cost}
        )
        for m in MODELS:
            for a in ARMS:
                key = m if supported else "clock"
                y = np.r_[1.0, covariates(e, item, key)] @ np.array(beta[key][a])
                require(abs(y[3] - y[0] + y[1] / 5) < 1e-5, "utility drift")
                rows.append(
                    {
                        "case": case,
                        "method": a,
                        "model": m,
                        "binary": int(supported),
                        "admission": e["admission"],
                        "spent": e["paid"] + e["wide"],
                        **dict(zip(LABELS, y.round(8), strict=True)),
                    }
                )
    return rows


def main(base, check, train):
    q = base / "confirm"
    root = q / "utility"
    pins = {str(p): digest(p) for p in (root / "plan.json", q / "policy/plan.json")}
    source = ep.pins(
        ep.SOURCE,
        [
            "shift_utility.py",
            "shift_spectral_graph.py",
            "shift_spectral_data.py",
            "construct_spectral_graph.py",
            "frontier_trials.py",
            "phase_tie_repair.py",
            "response_intervene_bits.py",
            "next_paid_quartet.py",
        ],
    )
    beta = fit(base, pins)
    prior = root / "binary/model.json"
    if prior.exists():
        require(read(prior)["fit"] == beta, "binary fit changed")
        pins[str(prior)] = digest(prior)
    trained = ep.encode(
        {"source": source, "inputs": pins, "fit": beta, "rate": RATE, "labels": LABELS}
    )
    ep.publish(root, {"model.json": trained}, check or (root / "model.json").exists())
    print("model", ep.sha(trained), flush=True)
    if train:
        return
    pins = {str(root / "model.json"): ep.sha(trained)}
    launch = q / "panel/start.json"
    pins[str(launch)] = digest(launch)
    require(
        read(launch)[str(root / "plan.json")] == digest(root / "plan.json"),
        "plan drift",
    )
    rows = forecast(q, beta, pins)
    predictions = ep.tsv(rows)
    files = {
        "predictions.tsv": predictions,
        "freeze.json": ep.encode(
            {
                "inputs": pins,
                "files": {"predictions.tsv": ep.sha(predictions)},
                "arms": ARMS,
                "seed": SEED,
            }
        ),
    }
    ep.publish(root, files, check)
    print("sealed", len(rows), ep.sha(files["freeze.json"]))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    cli.add_argument("--train", action="store_true")
    args = cli.parse_args()
    main(args.archive.resolve(), args.check, args.train)
