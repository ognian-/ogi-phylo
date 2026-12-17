"""Reconcile live costs, select only prepaid decisions and grade matched right purchases."""

import argparse
from pathlib import Path

import numpy as np
from frontier_actions import digest, read, require, table
from futures_race_model import METHODS, SEED, STAGES, votes
from futures_race_profile import owner
from reach_panel_runs import pin
from survive_predict import read_rows

FEE = 1_250_000
CAP = 56_000_000
CONTROLS = ("tbr8", "tbr10", "tbr12", "both")
GROUPS = ("base", "multi")


def key_indices(group):
    return [(group, f"test-{i:03}") for i in range(64 if group == "base" else 16)]


def price(row, menu, stage):
    fees = int(menu) if stage == "menu" and row["mode"].startswith("tbr") else 0
    bill = int(row["total"]) + FEE + fees
    require(0 < bill <= CAP and stage in STAGES, "unpaid menu")
    return bill


def locked(w):
    root = w / "race"
    for s in ("training_seal", "lock"):
        pin(root / (s + ".json"))
    pin(w / "rights/label-dispatch.json")
    require(
        str(root / "lock.json") in read(w / "rights/label-dispatch.json"),
        "no preadmission seal",
    )
    ps = [
        {k: v if k in ("group", "case", "stage") else float(v) for k, v in r.items()}
        for r in read_rows(root / "predictions.tsv")
    ]
    choices = read_rows(root / "decisions.tsv")
    expected = [
        p for stage in STAGES for p in votes([r for r in ps if r["stage"] == stage])
    ]
    require(
        [{k: str(v) for k, v in r.items()} for r in expected] == choices,
        "frozen votes changed",
    )
    predictions = {(owner(r), r["stage"]): r for r in ps}
    decisions = {(owner(r), r["stage"], r["method"]): int(r["buy"]) for r in choices}
    require(
        len(predictions) == 160 and len(decisions) == 160 * len(METHODS),
        "missing votes",
    )
    return predictions, decisions


def market(w):
    root = w / "rights"
    for src in ("dispatch", "ready", "label", "tbr", "grade"):
        pin(root / (src + ".json"))

    def get(label):
        return read_rows(root / (label + ".tsv"))

    def index(label):
        return {owner(r): r for r in get(label)}

    def by_mode(label):
        return {(owner(r), r["mode"]): r for r in get(label)}

    opening = index("opening")
    tbr = index("tbr")
    label = index("label")
    fees = {i: int(r["charge"]) for i, r in label.items()}
    for k, r in index("entry/timing").items():
        amount = (
            sum(
                int(r[t]) for t in ("parse_inside_outside_ns", "beam_ns", "assembly_ns")
            )
            + 79
        ) // 80
        require(fees[k] == amount and fees[k] + FEE <= 4_000_000, "menu tariff")
    trials = by_mode("contrasts")
    runs = by_mode("runs")
    require(trials.keys() == runs.keys() and len(runs) == 400, "incomplete market")
    for group in GROUPS:
        for i in key_indices(group):
            a, x, y = opening[i], tbr[i], label[i]
            common = (
                sum(int(a[k]) for k in ("generator", "pilot", "work"))
                + int(x["work"])
                + int(x["charge"])
            )
            for mode in (*CONTROLS, "race"):
                r = runs[i, mode]
                q = trials[i, mode]
                dual = mode in ("race", "both")
                start = common + (int(y["work"]) + fees[i] if dual else 0)
                folder = Path(r["folder"])
                require(
                    digest(folder / "check.stdout") == r["receipt"], "wrong receipt"
                )
                proof = max(
                    int(z.get("lower") or 0) for z in (a, x, y if dual else x, r)
                )
                require(
                    start == int(r["spent"])
                    and int(r["remaining"]) + start == CAP - 4_000_000
                    and int(r["work"]) <= int(r["remaining"])
                    and int(r["work"]) + start == int(r["total"]) == int(q["total"])
                    and int(r["price"])
                    == int(q["price"])
                    >= proof
                    == int(q["floor"] or 0),
                    ("invalid terminal invoice", i, mode),
                )
                require(
                    all(
                        r[k] == q[k]
                        for k in (
                            "admission",
                            "job2",
                            "job4",
                            "job6",
                            "job8",
                            "job10",
                            "job12",
                            "order",
                            "jobs",
                        )
                    ),
                    "time series drift",
                )
    return trials, fees


def interval(sample):
    x = np.asarray(sample)
    require(x.ndim == 1 and len(x) > 0, "one response per founder")
    ids = np.random.default_rng(SEED).integers(0, len(x), size=(5000, len(x)))
    lo, hi = np.percentile(x[ids].sum(1), [2.5, 97.5])
    return {
        "saving": int(x.sum()),
        "wins": int(sum(x > 0)),
        "losses": int(sum(x < 0)),
        "lo": float(lo),
        "hi": float(hi),
    }


def endpoint(trials, fees, i, stage, mode):
    row = trials[i, mode]
    return {
        "group": i[0],
        "case": i[1],
        "stage": stage,
        "mode": mode,
        "work": price(row, fees[i], stage),
        "score": int(row["price"]),
        "lower": int(row["floor"] or 0),
        "jobs": int(row["jobs"]),
        "complete": int(
            int(row["jobs"]) == int(mode[3:])
            if mode.startswith("tbr")
            else int(row["jobs"]) == 8
        ),
    }


def comparison(a, b):
    require([owner(r) for r in a] == [owner(r) for r in b], "founder pairing")
    pairs = list(zip(a, b, strict=True))
    return {
        **interval([y["score"] - x["score"] for x, y in pairs]),
        **{
            "lb_" + k: v
            for k, v in interval([x["lower"] - y["lower"] for x, y in pairs]).items()
        },
        "jobs_delta": sum(x["jobs"] - y["jobs"] for x, y in pairs),
        "work_delta": sum(x["work"] - y["work"] for x, y in pairs),
    }


def policies(w):
    _, votes_by = locked(w)
    trials, fees = market(w)
    detail, totals, comparisons, matched = [], [], [], []
    for group in GROUPS:
        keys = key_indices(group)
        for stage in STAGES:
            paths = {}
            for m in METHODS:
                selected = {i for i in keys if votes_by[i, stage, m]}
                batches = {
                    mode: [
                        endpoint(
                            trials, fees, i, stage, mode if i in selected else "tbr8"
                        )
                        for i in keys
                    ]
                    for mode in ("race", *CONTROLS)
                }
                rows = batches["race"]
                paths[m] = rows
                require(
                    len(selected) == len(keys) // 4
                    or m in ("always", "never", "positive"),
                    "unequal quota",
                )
                detail.extend(
                    {**r, "method": m, "buy": int(owner(r) in selected)} for r in rows
                )
                head = {
                    "stage": stage,
                    "group": group,
                    "method": m,
                    "bought": len(selected),
                }
                totals.append(
                    {
                        **head,
                        **{
                            k: sum(r[k] for r in rows)
                            for k in ("score", "lower", "work", "jobs", "complete")
                        },
                        "owned": sum(r["lower"] > 0 for r in rows),
                        "max": max(r["work"] for r in rows),
                        **comparison(rows, batches["tbr8"]),
                    }
                )
                for mode in CONTROLS:
                    matched.append(
                        {**head, "replace": mode, **comparison(rows, batches[mode])}
                    )
            for m in METHODS:
                for ref in (
                    "temporal",
                    "direct",
                    "shuffle",
                    "uniform",
                    "survival",
                    "always",
                    "never",
                ):
                    if m != ref:
                        comparisons.append(
                            {
                                "stage": stage,
                                "group": group,
                                "method": m,
                                "control": ref,
                                "changed": sum(
                                    votes_by[i, stage, m] != votes_by[i, stage, ref]
                                    for i in keys
                                ),
                                **comparison(paths[m], paths[ref]),
                            }
                        )
    billed = {
        (owner(r), r["stage"], r["method"]): r
        for r in read_rows(w / "rights/billed.tsv")
    }
    require(len(billed) == len(detail) == 1600, "unpaired invoices")
    for x in detail:
        z = billed[owner(x), x["stage"], x["method"]]
        require(
            z["mode"] == x["mode"]
            and z["buy"] == str(x["buy"])
            and int(z["price"]) == x["score"]
            and int(z["floor"]) == x["lower"]
            and int(z["total"]) == x["work"],
            "independent invoice disagreement",
        )
    return {
        "policies": detail,
        "totals": totals,
        "comparisons": comparisons,
        "matched": matched,
    }


def run(fn):
    cli = argparse.ArgumentParser(description=fn.__doc__)
    cli.add_argument("f", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    for name, batch in fn(args.f.resolve()).items():
        path = args.f / "race" / (name + ".tsv")
        rows = list(batch)
        table(path, rows, check=args.check or path.exists())
        print(name, len(rows))


if __name__ == "__main__":
    run(policies)
