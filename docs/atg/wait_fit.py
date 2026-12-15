"""Fit immediate and delayed schedules on training trajectories only.

The cheap model sees no rank features or charges. The paid model learns from
the corresponding five paid trajectories. The optional spectral correction
can move utility only between a producer and its one-slice deferral.
"""

import argparse
import csv
from pathlib import Path

import numpy as np
from rank_grade import FEE, RIDGE, K, linear
from wait_trials import (
    CAP,
    CHEAP,
    CONTROLS,
    PAID,
    digest,
    gate,
    read,
    receipt,
    save,
    validate,
)

SEED = 374092
DIM = 48
INSTANT = [0, 1]
DEFER = [3, 4]
ENDPOINTS = (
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


def gather(folder, plan, split, tokens):
    rows = []
    seen = set()
    for case in plan[split]:
        arms = (*CHEAP, *PAID) if split == "train" else (*CONTROLS, *tokens)
        current = {}
        snapshot = measured = None
        for arm in arms:
            path = folder / "runs" / case / arm
            r, events = receipt(path)
            e = events[0]
            key = [
                r["observations_sha256"],
                *[
                    e[k]
                    for k in (
                        "incumbent",
                        "candidate",
                        "generation",
                        "snapshot",
                        "epoch",
                        "features",
                    )
                ],
            ]
            if snapshot is None:
                snapshot = key
                if key[0] in seen:
                    raise ValueError(f"duplicate observation {case}")
                seen.add(key[0])
            if key != snapshot:
                raise ValueError(f"changed initial observation {case} {arm}")
            q, g = e.get("rank"), e.get("gate")
            if q is not None:
                fields = {k: v for k, v in q.items() if k != "scores"}
                if measured is None:
                    measured = fields
                if fields != measured or q["features"][:12] != e["features"]:
                    raise ValueError(f"changed pilot {case} {arm}")
            if (arm in CHEAP or arm in PAID) and (
                e["selected"] != arm.removeprefix("cheap-") or bool(q) != (arm in PAID)
            ):
                raise ValueError(f"wrong fixed schedule {case} {arm}")
            if arm in tokens:
                spec = tokens[arm]
                if r["settings"]["route_model"] != spec["model"] or r["settings"].get(
                    "rank_gate"
                ) != gate(spec, case):
                    raise ValueError(f"policy drift {case} {arm}")
                if bool(q) != (g is None or g["buy"]):
                    raise ValueError(f"pilot mismatch {case} {arm}")
            row = {
                "case": case,
                "arm": arm,
                "first": e["selected"],
                "reason": e["reason"],
                "cheap": e["features"],
                "gate": g["choice"] if g else "",
                "margin": g["gap"] if g else "",
                "paid": int(q is not None),
                "complete": int(bool(q and q["complete"])),
                "features": q["features"] if q else [],
                "pilot": q["work"] if q else 0,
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
                "observation": key[0],
                "literal": r["best_checked"]["literal_sha256"],
                "grammar": r["grammar"]["source_sha256"],
            }
            if arm in tokens:
                fixed = ("" if q else "cheap-") + row["first"]
                for k in ENDPOINTS:
                    if row[k] != current[fixed][k]:
                        raise ValueError(
                            f"trajectory mismatch {case} {arm} vs {fixed} at {k}"
                        )
            current[arm] = row
            rows.append(row)
    return rows, seen


def timing(x, y, cases, shuffled):
    """Residualize two within-producer advantages and six spectral channels."""
    base, spectrum = x[:, :42], x[:, 42:].copy()
    folds = np.empty(len(y), dtype=int)
    rng = np.random.default_rng(SEED)
    for suffix in "57":
        idx = [j for j, c in enumerate(cases) if c.split("-")[0].endswith(suffix)]
        folds[rng.permutation(idx)] = np.arange(len(idx)) % K
        permutation = rng.permutation(idx)
        if shuffled:
            spectrum[idx] = spectrum[permutation]
    target = np.hstack([y[:, DEFER] - y[:, INSTANT], spectrum])
    residual = np.empty_like(target)
    for k in range(K):
        test = folds == k
        b = linear(base[~test], target[~test])
        residual[test] = target[test] - (b[0] + base[test] @ b[1:])
    slopes = linear(residual[:, 2:], residual[:, :2])[1:]
    # Compute the innovation relative to the full-training projection.
    shift = np.vstack([-linear(base, spectrum) @ slopes, slopes])
    b = np.pad(linear(base, y), ((0, 6), (0, 0)))
    b[:, INSTANT] -= 0.5 * shift
    b[:, DEFER] += 0.5 * shift
    return b


def encode(b, costs):
    scale = 1e9 / max(1, np.abs(b).max())
    weights = np.rint(b.T * scale).astype(np.int64)
    return np.column_stack([costs, weights])


def token(kind, threshold, rows):
    return f"{kind},{threshold}," + ",".join(map(str, rows.ravel()))


def fit(rows, held):
    data = {}
    for row in rows:
        data.setdefault(row["case"], {})[row["arm"]] = row

    def training(arms, key):
        cases = [c for c, r in data.items() if arms == CHEAP or r["wide"]["complete"]]

        def values(k):
            return np.array([[data[c][a][k] for a in arms] for c in cases])

        x = values(key)[:, 0, :].astype(float)
        objective = values("gap") + FEE * values("work") / 1e6
        y = objective[:, 2:3] - objective
        costs = np.rint(
            np.median(values("work") - values("first_work"), axis=0)
        ).astype(np.int64)
        costs[2] = 0
        return cases, x, y, costs, CAP - values("first_work")[:, 0]

    _, cheap, target, prices, available = training(CHEAP, "cheap")
    g = encode(linear(cheap, target), prices)
    margins = []
    for f, left in zip(cheap, available, strict=True):
        scores = sorted(
            (
                int(row[1])
                + sum(int(a) * int(b) for a, b in zip(row[2:], f, strict=True))
                for row in g
                if row[0] <= left
            ),
            reverse=True,
        )
        if len(scores) >= 2:
            margins.append(scores[0] - scores[1])
    # Buy near the least certain third of training forks. No held outcomes
    # or predictor values are needed, even for the random comparison.
    threshold = sorted(margins)[(len(margins) - 1) // 3]
    screen = token("g1", threshold, g)
    never = token("g1", -1, g)
    cases, x, y, costs, _ = training(PAID, "features")
    if len(cases) < K or x.shape[1] != DIM:
        raise ValueError("insufficient complete training probes")
    direct = token(
        "r2", 0, encode(np.pad(linear(x[:, :42], y), ((0, 6), (0, 0))), costs)
    )
    spectral = token("r2", 0, encode(timing(x, y, cases, False), costs))
    shuffled = token("r2", 0, encode(timing(x, y, cases, True), costs))
    rng = np.random.default_rng(SEED + 1)
    assignment = {c: False for c in held}
    for group in ("new5", "new7"):
        members = sorted(c for c in held if c.startswith(group))
        for c in rng.permutation(members)[: len(members) // 3]:
            assignment[str(c)] = True

    def spec(model, gate=None, assignment=None):
        return {"model": model, "gate": gate, "assignment": assignment}

    return {
        "cheap": spec(direct, never),
        "direct": spec(direct),
        "spectral": spec(spectral),
        "shuffled": spec(shuffled),
        "select-direct": spec(direct, screen),
        "select": spec(spectral, screen),
        "blind": spec(spectral, screen, assignment),
    }


def write(path, rows):
    with path.open("x") as f:
        out = csv.DictWriter(f, fieldnames=rows[0], delimiter="\t")
        out.writeheader()
        out.writerows(rows)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path)
    parser.add_argument("stage", choices=("freeze", "grade"))
    args = parser.parse_args()
    folder = args.folder.resolve()
    plan = validate(folder)
    pins = {
        "plan": digest(folder / "PLAN.json"),
        "driver": digest(Path(__file__)),
        "regression": digest(Path(__file__).with_name("rank_grade.py")),
        "train_build": digest(folder / "train.json"),
    }
    if args.stage == "freeze":
        rows, seen = gather(folder, plan, "train", {})
        tokens = fit(rows, plan["held"])
        write(folder / "train.tsv", rows)
        save(
            folder / "models.json",
            {
                **pins,
                "tokens": tokens,
                "founders": sorted(seen),
                "fee": FEE,
                "ridge": RIDGE,
                "folds": K,
                "seed": SEED,
                "training": digest(folder / "train.tsv"),
            },
        )
    else:
        model = read(folder / "models.json")
        if (
            any(model[k] != v for k, v in pins.items())
            or digest(folder / "train.tsv") != model["training"]
            or read(folder / "held.json")["models"] != digest(folder / "models.json")
        ):
            raise ValueError("changed model inputs")
        rows, seen = gather(folder, plan, "held", model["tokens"])
        if seen.intersection(model["founders"]):
            raise ValueError("overlapping split")
        write(folder / "held.tsv", rows)
    print(args.stage, len(rows), "runs", len(seen), "founders")


if __name__ == "__main__":
    main()
