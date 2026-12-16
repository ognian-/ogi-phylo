"""Founder-level marginal losses, schedule selections, and opportunity accounting."""

import argparse
from collections import Counter, defaultdict
from itertools import combinations
from pathlib import Path

import geo_panel as ep
import numpy as np
from construct_spectral_grade import endpoint, extract
from frontier_actions import digest, read, require
from resume_spectral import MODELS
from resume_spectral_data import ALL, MENU, SEED


def interval(data):
    x = np.array(data, float)
    if not len(x):
        return None, None
    z = np.random.default_rng(SEED).choice(x, (5000, len(x))).mean(1)
    return tuple(np.quantile(z, [0.025, 0.975]).round(6))


def verify(q):
    root = q / "spectral"
    freeze = read(root / "freeze.json")
    ep.require_pins(root, freeze["files"])
    ep.require_pins(root, freeze["inputs"])
    ep.require_pins(ep.SOURCE, freeze["source"])
    launch = q / "active/launch.json"
    require(
        read(launch)[str(root / "freeze.json")] == digest(root / "freeze.json"),
        "dispatch",
    )
    paidlock = read(root / "paid-lock.json")
    ep.require_pins(root, paidlock)
    ep.require_pins(root, read(root / "unseen.json")["files"])
    files = [
        root / "freeze.json",
        root / "paid-lock.json",
        root / "paid.tsv",
        root / "unseen-cost.json",
        launch,
        q / "active/history.tsv",
        Path(__file__),
    ]
    pins = {str(f): digest(f) for f in files}
    labels = extract(q / "active/history.tsv", ("case", "method"))
    predictions = extract(root / "predictions.tsv", ("case", "method", "model"))
    donors = extract(root / "donors.tsv", ("case", "method"))
    paid = extract(root / "paid.tsv", ("case",))
    tasks = extract(root / "unseen.tsv", ("case",))
    cases = sorted({c for c, _ in labels})
    require(
        len(cases) == 64 and len(predictions) == 64 * len(ALL) * len(MODELS), "coverage"
    )
    actual = {}
    for c in cases:
        base = labels[c, "neutral"]
        for a in ALL:
            r = labels[c, a]
            quote = donors[c, a]
            receipt = q / "active" / c / a / "check.stdout"
            require(
                digest(receipt) == r["receipt"]
                and read(receipt)["best_checked"]["TOTAL"] == int(r["score"])
                and quote["price"] == r["quoted"]
                and int(quote["work"]) == int(r["construct_work"])
                and base["before"] == r["before"]
                and int(r["jobs"]) == 8,
                "trajectory drift",
            )
            y = int(base["score"]) - int(r["score"])
            work = (int(r["work"]) - int(base["work"])) / 1e6
            f = endpoint(r["best_lower"])
            b = endpoint(base["best_lower"])
            actual[c, a] = {
                "score": int(r["score"]),
                "gain": y,
                "work": work,
                "charge": int(r["work"]),
                "proposal": int(r["construct_work"]),
                "floor": None if f is None or b is None else f - b,
                "utility": round(y - work / 5, 8),
                "arrival": int(r["arrival"]),
                "shape": predictions[c, a, "direct"]["shape"],
            }
        eligible = tasks[c,]["status"] == "offer"
        require(eligible == ((c,) in paid), "broad coverage")
        if eligible:
            receipt = root / "unseen" / c / "check.stdout"
            r = paid[c,]
            require(
                digest(receipt) == r["receipt"]
                and read(receipt)["best_checked"]["TOTAL"] == int(r["score"])
                and tasks[c,]["price"] == r["quoted"],
                "broad drift",
            )
    return cases, predictions, actual, paid, pins


def losses(cases, pred, actual):
    for group, arms in (
        ("restricted", MENU[1:]),
        ("wide", ("active-wide",)),
        ("active", ("active",)),
        ("windows", ("shift", "larger")),
    ):
        for target in ("gain", "work", "floor", "utility"):
            values = defaultdict(list)
            n = 0
            positive = negative = 0
            for c in cases:
                for a in arms:
                    y = actual[c, a][target]
                    if y is None:
                        continue
                    n += 1
                    positive += int(y > 0)
                    negative += int(y < 0)
                    values[c].append(
                        [(float(pred[c, a, m][target]) - y) ** 2 for m in MODELS]
                    )
            x = np.stack([np.mean(v, 0) for v in values.values()])
            row = {
                "group": group,
                "target": target,
                "available": n,
                "founders": len(values),
                "positive": positive,
                "negative": negative,
                **dict(zip(MODELS, x.mean(0).round(8), strict=True)),
            }
            for m in ("price", "direct", "shuffle"):
                d = x[:, MODELS.index("spectral")] - x[:, MODELS.index(m)]
                row["lo_" + m], row["hi_" + m] = interval(d)
            yield row


def decision(pred, actual, c, model, target):
    if model == "oracle":
        return max(MENU, key=lambda a: actual[c, a][target])
    if model in MENU:
        return model
    return max(MENU, key=lambda a: float(pred[c, a, model][target]))


def select(cases, pred, actual):
    for target in ("gain", "utility"):
        for c in cases:
            best = max(actual[c, a][target] for a in MENU)
            for m in (*MODELS, *MENU, "oracle"):
                a = decision(pred, actual, c, m, target)
                r = actual[c, a]
                yield {
                    "target": target,
                    "case": c,
                    "model": m,
                    "choice": a,
                    "regret": round(best - r[target], 8),
                    **r,
                }


def compare(cases, choices):
    for target in ("gain", "utility"):
        rows = {(r["case"], r["model"]): r for r in choices if r["target"] == target}
        for m in (*MODELS, *MENU, "oracle"):
            part = [rows[c, m] for c in cases]
            counts = Counter(r["choice"] for r in part)
            yield {
                "target": target,
                "model": m,
                **{a: counts[a] for a in MENU},
                **{
                    k: round(sum(r[k] for r in part), 8)
                    for k in (
                        "arrival",
                        "score",
                        "charge",
                        "proposal",
                        "gain",
                        "work",
                        "utility",
                        "regret",
                    )
                },
            }


def disagreements(cases, choices):
    for target in ("gain", "utility"):
        rows = {(r["case"], r["model"]): r for r in choices if r["target"] == target}
        for m, b in combinations(
            ("spectral", *(k for k in MODELS if k != "spectral")), 2
        ):
            d = [rows[c, m][target] - rows[c, b][target] for c in cases]
            changed = [c for c in cases if rows[c, m]["choice"] != rows[c, b]["choice"]]
            physical = [
                c for c in changed if rows[c, m]["shape"] != rows[c, b]["shape"]
            ]
            lo, hi = interval(d)
            yield {
                "target": target,
                "model": m,
                "rival": b,
                "changed": len(changed),
                "physical": len(physical),
                "win": sum(x > 0 for x in d),
                "tie": sum(x == 0 for x in d) - len(cases) + len(changed),
                "loss": sum(x < 0 for x in d),
                "saving": round(sum(d), 8),
                "mean": round(float(np.mean(d)), 8),
                "lo": lo,
                "hi": hi,
                "physical_cases": ",".join(physical),
            }


def opportunity(cases, pred, actual, paid):
    for c in cases:
        nominated = {decision(pred, actual, c, m, "gain") for m in MODELS}
        shapes = {actual[c, a]["shape"] for a in nominated}
        best = min(actual[c, a]["score"] for a in MENU)
        full = min(actual[c, a]["score"] for a in ALL)
        nominees = min(actual[c, a]["score"] for a in nominated)
        first = min(actual[c, a]["arrival"] for a in ALL)
        r = paid.get((c,))
        trial = int(r["score"]) if r else None
        yield {
            "case": c,
            "arms": len(nominated),
            "nominated_shapes": len(shapes),
            "priced_shapes": len({actual[c, a]["shape"] for a in ALL}),
            "nominated": nominees,
            "restricted": best,
            "wide": full,
            "broad": trial,
            "missed": nominees - best,
            "wide_gain": best - full,
            "offmenu_admission": max(0, first - int(r["arrival"])) if r else None,
            "offmenu_gain": max(0, full - trial) if r else None,
            "combined_best": min(full, trial) if r else full,
        }


def main(q, check):
    cases, pred, actual, paid, pins = verify(q)
    choices = list(select(cases, pred, actual))
    data = {
        "loss": list(losses(cases, pred, actual)),
        "choices": choices,
        "summary": list(compare(cases, choices)),
        "disagreements": list(disagreements(cases, choices)),
        "opportunities": list(opportunity(cases, pred, actual, paid)),
    }
    out = {k + ".tsv": ep.tsv(v) for k, v in data.items()}
    out["check.json"] = ep.encode(
        {"inputs": pins, "files": {k: ep.sha(v) for k, v in out.items()}}
    )
    ep.publish(q / "spectral/grade", out, check)
    print(ep.sha(out["check.json"]))
    print(out["summary.tsv"].decode())


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    main(args.archive.resolve(), args.check)
