"""Fit first-fork utilities only on training trajectories and verify native held choices."""

import argparse
import csv
from collections import Counter
from pathlib import Path

import numpy as np
from route_trials import ARMS, CAP, digest, read, receipt, save, validate


def table(folder, cases, tokens):
    rows = []
    for case in cases:
        start = len(rows)
        reference = None
        fixed = {}
        for arm in [*ARMS, *(["auto", *tokens] if tokens else [])]:
            dest = folder / "runs" / case / arm
            r, decisions = receipt(dest)
            first = decisions[0]
            key = [
                first[k]
                for k in (
                    "incumbent",
                    "features",
                    "contested",
                    "work",
                    "candidate",
                    "generation",
                    "snapshot",
                )
            ]
            if reference is None:
                reference = key
            if key != reference or r["settings"]["route_work"] != CAP:
                raise ValueError(f"unmatched initial fork {dest}")
            checked = read(dest / "replay.json")
            if (
                checked["proofs"] != len(r["proofs"])
                or checked["grammar"]["source_sha256"] != r["grammar"]["source_sha256"]
            ):
                raise ValueError(f"incomplete replay {dest}")
            row = {
                "case": case,
                "arm": arm,
                "first": first["selected"],
                "schedule": " ".join(d["selected"] for d in decisions),
                "features": first["features"],
                "contested": first["contested"],
                "incumbent": first["incumbent"],
                "total": r["best_checked"]["TOTAL"],
                "ua": r["best_checked"]["actual_UA"],
                "literal": r["best_checked"]["literal_sha256"],
                "grammar": r["grammar"]["source_sha256"],
                "lower": r["lower_bound"],
                "upper": r["upper_bound"],
                "gap": r["gap"],
                "optimal": r["globally_optimal"],
                "searches": r["searches"],
                "proofs": checked["proofs"],
                "work": r["route_work"],
                "decision": r["decision_work"],
                "initial": first["work"],
                "wall_ns": r["wall_ns"],
                "calls_uphill": r["uphill_calls"],
                "calls_retain": r.get("retentions", 0),
                "request": r["request_work"] + r["conditional_work"],
            }
            if arm in ARMS:
                fixed[arm] = row
                if row["first"] != arm:
                    raise ValueError(f"unavailable fixed action {dest}")
            if arm in tokens:
                expected = predict(tokens[arm], first)
                if (
                    expected != row["first"]
                    or r["settings"]["route_model"] != tokens[arm]
                ):
                    raise ValueError(f"policy mismatch {dest}")
                for k in (
                    "schedule",
                    "work",
                    "total",
                    "ua",
                    "lower",
                    "upper",
                    "literal",
                    "grammar",
                    "proofs",
                ):
                    if fixed[expected][k] != row[k]:
                        raise ValueError((dest, k, fixed[expected][k], row[k]))
            rows.append(row)
        for row in rows[start:]:
            row["base_delta"] = fixed["base"]["total"] - row["total"]
            row["gap_delta"] = fixed["base"]["gap"] - row["gap"]
            row["regret"] = row["total"] - min(f["total"] for f in fixed.values())
            row["gap_regret"] = row["gap"] - min(f["gap"] for f in fixed.values())
    return rows


def predict(token, first):
    """Integer inference with the same eligibility and first-maximum tie break."""
    values = list(map(int, token.split(",")[1:]))
    if len(values) != 14 * len(ARMS):
        raise ValueError("model dimensions")
    feasible = []
    for j, arm in enumerate(ARMS):
        cost, intercept, *weights = values[j * 14 : (j + 1) * 14]
        if cost > first["budget"] - first["work"]:
            continue
        if arm in ("uphill", "retain") and not first["contested"]:
            continue
        if arm == "retain" and not first["can_retain"]:
            continue
        score = intercept + sum(
            a * b for a, b in zip(weights, first["features"], strict=True)
        )
        feasible.append((score, -j, arm))
    return max(feasible)[2] if feasible else "base"


def fit(folder, plan, rows):
    x = np.array([r["features"] for r in rows if r["arm"] == "base"], float)
    n = len(x)
    mean = x.mean(axis=0)
    std = x.std(axis=0)
    std[std == 0] = 1
    z = (x - mean) / std

    def column(k):
        return np.array([r[k] for r in rows], float).reshape(n, len(ARMS))

    # Feasibility uses the measured median remaining trajectory charge.
    # The controller has already paid for the initial feature pass.
    costs = np.rint(np.median(column("work") - column("initial"), axis=0)).astype(int)
    tokens = {}
    # A third, joint objective buys reductions in the *replayed interval*
    # at the same price as improvements in the checked tree.
    fees = {**plan["fees"], "joint": plan["fees"]["priced"]}
    for name, fee in fees.items():
        work = column("work")
        metric = "gap_delta" if name == "joint" else "base_delta"
        y = column(metric) - fee * (work - work[:, 0:1]) / 1e6
        slopes = (
            np.linalg.solve(
                z.T @ z + plan["ridge"] * n * np.eye(x.shape[1]),
                z.T @ (y - y.mean(axis=0)),
            )
            / std[:, None]
        )
        intercept = y.mean(axis=0) - mean @ slopes
        coefs = np.vstack((intercept, slopes)).T
        scale = 1e9 / max(1, np.abs(coefs).max())
        weights = np.rint(coefs * scale).astype(int)
        data = np.column_stack((costs, weights))
        tokens[name] = "p1," + ",".join(map(str, data.ravel()))
    save(
        folder / "models.json",
        {
            "plan": digest(folder / "PLAN.json"),
            "driver": digest(Path(__file__)),
            "train": digest(folder / "train.tsv"),
            "fees": fees,
            "tokens": tokens,
        },
    )


def report(folder, split, rows):
    with (folder / f"{split}.tsv").open("x") as f:
        writer = csv.DictWriter(f, fieldnames=rows[0], delimiter="\t")
        writer.writeheader()
        writer.writerows(rows)
    for arm in dict.fromkeys(r["arm"] for r in rows):
        sub = [r for r in rows if r["arm"] == arm]
        counts = Counter(r["first"] for r in sub)
        total = {
            k: sum(r[k] for r in sub)
            for k in (
                "total",
                "lower",
                "upper",
                "gap",
                "work",
                "decision",
                "proofs",
                "regret",
                "base_delta",
                "gap_delta",
                "gap_regret",
                "optimal",
                "calls_retain",
                "calls_uphill",
                "wall_ns",
            )
        }
        delta = [r["base_delta"] for r in sub]
        print(
            arm,
            total,
            "w/t/l",
            sum(v > 0 for v in delta),
            delta.count(0),
            sum(v < 0 for v in delta),
            "first",
            dict(counts),
        )


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path)
    parser.add_argument("stage", choices=["freeze", "grade"])
    args = parser.parse_args()
    folder = args.folder.resolve()
    plan = validate(folder)
    if args.stage == "freeze":
        rows = table(folder, plan["train"], {})
        report(folder, "train", rows)
        fit(folder, plan, rows)
    else:
        model = read(folder / "models.json")
        if (
            model["plan"] != digest(folder / "PLAN.json")
            or model["driver"] != digest(Path(__file__))
            or model["train"] != digest(folder / "train.tsv")
        ):
            raise ValueError("altered model inputs")
        report(folder, "held", table(folder, plan["held"], model["tokens"]))


if __name__ == "__main__":
    main()
