"""Fit paid schedules at a common fork, freeze, then grade independent native branches."""

import argparse
import csv
from collections import Counter
from pathlib import Path

import numpy as np
from rank_trials import (
    CAP,
    CONTROLS,
    PAID,
    RANK_WORK,
    digest,
    read,
    receipt,
    save,
    validate,
)

RIDGE, FEE, K, SEED, DIM = 0.25, 0.2, 6, 753147, 48


def linear(x, y):
    # Intercept then slopes in raw units. Equal founder weight.
    mean = x.mean(axis=0)
    scale = x.std(axis=0)
    scale[scale == 0] = 1
    z = (x - mean) / scale
    b = (
        np.linalg.solve(
            z.T @ z + RIDGE * len(z) * np.eye(z.shape[1]), z.T @ (y - y.mean(axis=0))
        )
        / scale[:, None]
    )
    return np.vstack([y.mean(axis=0) - mean @ b, b])


def extend(x, y, n):
    return np.pad(linear(x[:, :n], y), ((0, DIM - n), (0, 0)))


def contrast(x, y, cases, shuffled):
    # The correction preserves the mean utility of the two active arms.
    direct = x[:, :42]
    spectral = x[:, 42:].copy()
    groups = [
        [i for i, c in enumerate(cases) if c.split("-")[0].endswith(label)]
        for label in "57"
    ]
    if shuffled:
        rng = np.random.default_rng(SEED)
        for idx in groups:
            spectral[idx] = spectral[rng.permutation(idx)]
    targets = np.hstack([y[:, 0:1] - y[:, 1:2], spectral])
    hold = np.zeros(len(y), dtype=int)
    rng = np.random.default_rng(SEED + 1)
    for idx in groups:
        hold[rng.permutation(idx)] = np.arange(len(idx)) % K
    residual = np.zeros_like(targets)
    for fold in range(K):
        test = hold == fold
        b = linear(direct[~test], targets[~test])
        residual[test] = targets[test] - (b[0] + direct[test] @ b[1:])
    # No intercept for a zero spectral innovation.
    projection = linear(direct, spectral)
    slope = linear(residual[:, 1:], residual[:, :1])[1:]
    extra = np.vstack([-projection @ slope, slope])
    return extend(x, y, 42) + extra @ np.array([[0.5, -0.5]])


def tokenize(b, costs):
    scale = 1e9 / max(1, np.abs(b).max())
    weights = np.rint(b.T * scale).astype(np.int64)
    rows = np.column_stack([costs, weights])
    return (
        "r1,0," + ",".join(map(str, rows.ravel())) + "," + ",".join(["0"] * (DIM + 2))
    )


def schedules(rows):
    cases = [row["case"] for row in rows if row["arm"] == "wide"]
    n = len(cases)

    def values(k):
        return np.array([r[k] for r in rows], float).reshape(n, len(PAID))

    x = np.array([row["features"] for row in rows if row["arm"] == "wide"], float)
    mask = values("complete")[:, 0].astype(bool)
    if mask.sum() < K:
        raise ValueError("too few complete training probes")
    x = x[mask]
    cases = [c for c, v in zip(cases, mask, strict=True) if v]
    work = values("work")[mask]
    gap = values("gap")[mask]
    y = gap[:, 2:] - gap[:, :2] - FEE * (work[:, :2] - work[:, 2:]) / 1e6
    costs = np.rint(
        np.median((work - values("first_work")[mask])[:, :2], axis=0)
    ).astype(np.int64)
    models = {
        name: extend(x, y, k)
        for name, k in (("demand", 12), ("pressure", 32), ("direct", 42))
    }
    models["spectral"] = contrast(x, y, cases, False)
    models["shuffled"] = contrast(x, y, cases, True)
    return {name: tokenize(b, costs) for name, b in models.items()}


def predict(first, token):
    q = first["rank"]
    if not first["budget"] - first["work"]:
        return "off"
    if not q["complete"]:
        return "abstain"
    margin, *weights = map(int, token.split(",")[1:])
    blocks = [weights[j : j + DIM + 2] for j in range(0, len(weights), DIM + 2)]
    scores = [
        r[1] + sum(a * b for a, b in zip(r[2:], q["features"], strict=True))
        for r in blocks
    ]
    if scores != list(map(int, q["scores"])):
        raise ValueError("native utility mismatch")
    feasible = [
        (scores[i], -i, arm)
        for i, arm in enumerate(PAID[:2])
        if blocks[i][0] <= first["budget"] - first["work"]
    ]
    if not feasible or max(feasible)[0] <= scores[2] + margin:
        return "abstain"
    return max(feasible)[2]


def gather(folder, plan, split, tokens):
    rows = []
    arms = [*PAID]
    if split == "held":
        arms += ["heuristic", *tokens, *CONTROLS]
    seen = set()
    for case in plan[split]:
        start = len(rows)
        controls = {}
        observation = prefix = rank = None
        for arm in arms:
            dest = folder / "runs" / case / arm
            r, events = receipt(dest)
            e = events[0]
            key = [
                e[k]
                for k in (
                    "incumbent",
                    "snapshot",
                    "candidate",
                    "features",
                    "generation",
                    "epoch",
                )
            ]
            if prefix is None:
                prefix = key
                observation = r["observations_sha256"]
                rank = e["rank"]
                if observation in seen:
                    raise ValueError(f"duplicate founder {case}")
                seen.add(observation)
            if key != prefix or r["observations_sha256"] != observation:
                raise ValueError(f"mismatched initial view {dest}")
            q = e.get("rank", {})
            if arm not in CONTROLS and (
                # The fitted utilities are outputs. Validate them separately
                # from the common measurements, using the frozen token.
                {k: v for k, v in q.items() if k != "scores"} != rank
                or q["features"][:12] != e["features"]
                or len(q["features"]) != DIM
                or q["work"] != r["rank_work"]
                or q["allowance"] != min(RANK_WORK, CAP - e["work"] + q["work"])
                or any("rank" in later for later in events[1:])
            ):
                raise ValueError(f"inconsistent paid pilot {dest}")
            if arm in PAID and arm != e["selected"]:
                raise ValueError(f"unavailable arm {dest}")
            if arm in tokens and (
                r["settings"]["route_model"] != tokens[arm]
                or predict(e, tokens[arm]) != e["selected"]
            ):
                raise ValueError(f"integer selection failed {dest}")
            row = {
                "case": case,
                "arm": arm,
                "first": e["selected"],
                "reason": e["reason"],
                "features": q.get("features", []),
                "complete": q.get("complete", False),
                "hub": q.get("hub"),
                "rank": q.get("modular"),
                "negative": q.get("negative"),
                "count": q.get("count"),
                "distinct": q.get("distinct"),
                "lift": q.get("lift"),
                "prefix": q.get("prefix_work", 0),
                "pilot": q.get("work", 0),
                "extra": q.get("work", 0) - q.get("prefix_work", 0),
                "first_work": e["work"],
                "work": r["route_work"],
                "wall_ns": r["wall_ns"],
                "proofs": len(r["proofs"]),
                "searches": r["searches"],
                "total": r["best_checked"]["TOTAL"],
                "ua": r["best_checked"]["actual_UA"],
                "floor": r["lower_bound"],
                "upper": r["upper_bound"],
                "gap": r["gap"],
                "optimal": r["globally_optimal"],
                "observation": observation,
                "literal": r["best_checked"]["literal_sha256"],
                "grammar": r["grammar"]["source_sha256"],
            }
            if arm in PAID:
                controls[arm] = row
            elif arm not in CONTROLS:
                target = controls[e["selected"]]
                if any(
                    row[k] != target[k]
                    for k in (
                        "total",
                        "ua",
                        "floor",
                        "upper",
                        "gap",
                        "work",
                        "proofs",
                        "literal",
                        "grammar",
                        "searches",
                    )
                ):
                    raise ValueError(f"trajectory mismatch {dest}")
            rows.append(row)
        for row in rows[start:]:
            row["base_delta"] = controls["wide"]["total"] - row["total"]
            row["excess"] = row["gap"] - min(c["gap"] for c in controls.values())
    return rows, seen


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
                "floor",
                "upper",
                "gap",
                "work",
                "pilot",
                "prefix",
                "extra",
                "proofs",
                "excess",
                "optimal",
                "wall_ns",
            )
        }
        delta = [r["base_delta"] for r in sub]
        print(
            arm,
            total,
            "vs paid wide",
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
    parser.add_argument(
        "--frozen-driver",
        type=Path,
        help="Verify an archived training driver when only the grader changed",
    )
    args = parser.parse_args()
    folder = args.folder.resolve()
    plan = validate(folder)
    pins = {
        "plan": digest(folder / "PLAN.json"),
        "driver": digest(Path(__file__)),
        "train_build": digest(folder / "train.json"),
    }
    if args.frozen_driver and args.stage != "grade":
        parser.error("--frozen-driver is a grading option")
    if args.stage == "freeze":
        rows, seen = gather(folder, plan, "train", {})
        tokens = schedules(rows)
        report(folder, "train", rows)
        save(
            folder / "models.json",
            {
                **pins,
                "training": digest(folder / "train.tsv"),
                "founders": sorted(seen),
                "ridge": RIDGE,
                "fee": FEE,
                "folds": K,
                "seed": SEED,
                "tokens": tokens,
            },
        )
    else:
        model = read(folder / "models.json")
        if args.frozen_driver:
            pins["driver"] = digest(args.frozen_driver)
        if (
            any(model[k] != v for k, v in pins.items())
            or digest(folder / "train.tsv") != model["training"]
            or read(folder / "held.json")["models"] != digest(folder / "models.json")
        ):
            raise ValueError("changed model inputs")
        if args.frozen_driver:
            # Reconstruct each trained coefficient from the original paid
            # receipts. Never replace the frozen model or read held labels.
            train, obs = gather(folder, plan, "train", {})
            if sorted(obs) != model["founders"] or schedules(train) != model["tokens"]:
                raise ValueError("changed training function")
        rows, seen = gather(folder, plan, "held", model["tokens"])
        if seen.intersection(model["founders"]):
            raise ValueError("overlapping split")
        report(folder, "held", rows)


if __name__ == "__main__":
    main()
