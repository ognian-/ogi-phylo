"""Freeze leave-case-out exchange forecasts and run independent, warm LP paths."""

import argparse
import resource
import time
from collections import Counter
from pathlib import Path

import memory_shared
import numpy as np
from active_spectral import (
    BATCH,
    SEEDS,
    STEPS,
    TEST,
    TRAIN,
    M,
    Solver,
    install,
    pin,
    prepare,
    rr,
    setup,
    source_pins,
)
from frontier_actions import digest, read, require

ARMS = (
    "random",
    "rule",
    "paid",
    "adverse",
    "immediate",
    "no_face",
    "direct",
    "normalized",
    "spectral",
    "residual",
    "shuffle",
    "greedy",
    "uniform",
)
RICH = set(ARMS) - {"random", "rule", "paid", "no_face"}
SEED = 782318
EVAL = 24
TARGET = np.array([0.2, 0.65, 0.15])


def train(root, case):
    examples = []
    for other in TRAIN:
        if other != case:
            examples.extend(read(root / "spectral/train" / other / "labels.json"))
    xx = []
    yy = []
    group = []
    for j, r in enumerate(examples):
        require(r["case"] != case, "case contamination")
        xx.extend(r["X"])
        before = np.array(r["immediate"])
        after = np.array(r["delayed"])
        # Positive scale varies widely across benchmark conditions.
        # A zero stays zero. Above the within-round positive median,
        # additional gains receive diminishing credit.
        v = np.column_stack([before[:, 0], after[:, 0], after[:, 1]])
        for i, col in enumerate(v.T):
            active = col > 1e-7
            scale = np.median(col[active]) if np.any(active) else 1
            v[:, i] = np.where(active, col / (scale + col), 0.0)
        yy.extend(v)
        group.extend([j] * len(v))
    return np.array(xx), np.array(yy), np.array(group)


def predict(model, X, arm, seed, t):
    if arm == "random":
        return np.zeros(len(X))
    if arm == "rule":
        return X[:, 0]
    if arm == "paid":
        return X[:, 3]
    if arm == "adverse":
        return X[:, 13]
    mode = arm if arm in memory_shared.MODES else "direct"
    train_x, Y, groups = model
    if arm == "no_face":
        train_x = train_x[:, :13]
    pred = memory_shared.scores(
        train_x, Y, X, mode, seed=seed + 39116 + t, groups=groups
    )
    return pred[:, 0] if arm == "immediate" else pred @ TARGET


def choose(y, meta, seed, t, arm, seen):
    order = np.random.default_rng(np.random.SeedSequence([seed, t, 8])).permutation(
        len(y)
    )
    rank = order[np.argsort(-np.round(y[order], 10), kind="stable")]
    if arm in ("greedy", "random"):
        return list(map(int, rank[:BATCH]))
    selected = list(map(int, rank[: (BATCH - BATCH // 8)]))
    excluded = set(selected)
    if arm == "uniform":
        return (selected + [int(i) for i in order if i not in excluded])[:BATCH]
    # Spend the last eighth on under-sampled incoming sites. Break ties
    # by the arm's own forecast. Every choice keeps its named support.
    count = seen.copy()
    count.update(meta[i][2] for i in selected)
    candidates = [int(i) for i in rank if i not in excluded]
    while len(selected) < BATCH and candidates:
        nxt = min(candidates, key=lambda i: count[meta[i][2]])
        candidates.remove(nxt)
        count[meta[nxt][2]] += 1
        selected.append(nxt)
    return selected


def freeze(root):
    files = {
        str(f.resolve()): digest(f)
        for f in (
            Path(__file__),
            Path(memory_shared.__file__),
            Path(__file__).with_name("active_spectral_train.py"),
            Path(__file__).with_name("memory_spectral.py"),
            Path(__file__).with_name("active_spectral_hold.py"),
            root.parent / M / "release/install/bin/larch3",
        )
    }
    for case in TRAIN:
        files.update(source_pins(root, case, False))
        folder = root / "spectral/train" / case
        for f in folder.glob("*.json"):
            files[str(f)] = digest(f)
    for case in TEST:
        files.update(source_pins(root, case, True))
    return rr.encode(
        {
            "files": files,
            "cases": TEST,
            "arms": ARMS,
            "seeds": SEEDS,
            "steps": STEPS,
            "batch": BATCH,
            "utility": TARGET.tolist(),
            "comparison": "paired at full, min-discovery-CPU and min-scan quotas",
            "probes": EVAL,
            "verification": "All terminal banks intended, otherwise leading LP, direct, residual, spectral and rule on first seed at minimum. Frozen memory release.",
        }
    )


def run(root, case, seed, arm, initial, basis, gen, base_paid, forecaster, check):
    tic = time.process_time()
    start = time.monotonic()
    dest = root / "spectral/test" / case / str(seed) / arm
    if not check:
        dest.mkdir(parents=True)
    bank = initial
    model = Solver(bank, basis)
    solution = model.solve(bank)
    paid = base_paid.copy()
    seen = Counter()
    records = []
    times = []
    history = []
    full = {}
    for t in range(STEPS):
        stage = time.process_time()
        keys, meta, counts, X, _normal, p, piv, scan, adversary = prepare(
            gen, paid, bank, solution, model, seed, t, history, arm in RICH
        )
        y = predict(forecaster, X, arm, seed, t)
        ids = choose(y, meta, seed, t, arm, seen)
        pin(
            dest / f"pick-{t}.json",
            rr.encode(
                {
                    "case": case,
                    "seed": seed,
                    "arm": arm,
                    "t": t,
                    "X": X.tolist(),
                    "keys": keys,
                    "meta": meta,
                    "forecast": y.tolist(),
                    "actions": ids,
                    "value": solution[0],
                    "x": rr.sha(solution[1].astype("<f8").tobytes()),
                    "adverse": None if p is None else rr.sha(p.astype("<f8").tobytes()),
                }
            ),
            check,
        )
        chosen = {keys[i]: meta[i][0] for i in ids}
        require(
            len(chosen) == min(BATCH, len(keys)) and not set(chosen) & set(full),
            "wrong budget",
        )
        seen.update(meta[i][2] for i in ids)
        before = solution[0]
        paid.update({j: key for j, key in enumerate(chosen, len(bank.rhs))})
        cost = time.process_time() - stage
        full.update(chosen)
        bank = install(model, bank, chosen)
        solution = model.solve(bank)
        value, point, mass, pivots = solution
        require(
            value >= before - 1e-6 and min(bank.rows @ point - bank.rhs) > -1e-6,
            "nonmonotone",
        )
        records.append(
            {
                "t": t,
                "prior": before,
                "value": value,
                "price": float(X[ids, 0].mean()),
                "pivots": pivots,
                "face_pivots": piv,
                "counts": counts,
                "offered": len(keys),
                "selected": len(chosen),
                "new": int(np.sum(mass[-len(chosen) :] > 1e-8)),
                "weights": mass[len(initial.rhs) :].tolist(),
                "incoming": len(seen),
            }
        )
        times.append(
            {
                "scan": scan,
                "adverse": adversary,
                "decide": cost,
                "refit": time.process_time() - stage - cost,
                "cpu": time.process_time() - tic,
                "wall": time.monotonic() - start,
            }
        )
    endpoint = {
        "case": case,
        "arm": arm,
        "seed": seed,
        "records": records,
        "added": list(full.items()),
    }
    pin(dest / "mass.f64", solution[2].astype("<f8").tobytes(), check)
    pin(dest / "result.json", rr.encode(endpoint), check)
    if not check:
        pin(
            dest / "timing.json",
            rr.encode(
                {
                    "stages": times,
                    "cpu": time.process_time() - tic,
                    "wall": time.monotonic() - start,
                    "peak": resource.getrusage(resource.RUSAGE_SELF).ru_maxrss,
                }
            ),
        )
    print(
        case,
        seed,
        arm,
        round(solution[0], 8),
        sum(r["pivots"] for r in records),
        sum(r["face_pivots"] for r in records),
        round(time.process_time() - tic, 3),
        flush=True,
    )


def main(root, case, check, stream=None, arm=None):
    if case == "seal":
        pin(root / "spectral/freeze.json", freeze(root), check)
        return
    require(
        (root / "spectral/freeze.json").read_bytes() == freeze(root), "changed protocol"
    )
    tic = time.process_time()
    trainset = train(root, case)
    bank, gen, paid = setup(root, case, True)
    base = Solver(bank)
    value, x, weights, pivots = base.solve(bank)
    basis = base.h.getBasis()
    prefix = root / "spectral/test" / case
    if not check:
        prefix.mkdir(parents=True, exist_ok=True)
        if not (prefix / "start.json").exists():
            pin(
                prefix / "start.json",
                rr.encode(
                    {
                        "value": value,
                        "cpu": time.process_time() - tic,
                        "pivots": pivots,
                        "x": rr.sha(x.astype("<f8").tobytes()),
                        "mass": rr.sha(weights.astype("<f8").tobytes()),
                    }
                ),
            )
    verify = read(prefix / "start.json")
    require(verify["x"] == rr.sha(x.astype("<f8").tobytes()), "start drift")
    print(case, "start", value, pivots, time.process_time() - tic, flush=True)
    for seed in [stream] if stream else SEEDS:
        random_order = np.random.default_rng(SEED + seed).permutation(ARMS)
        for policy in [arm] if arm else random_order:
            run(
                root,
                case,
                int(seed),
                str(policy),
                bank,
                basis,
                gen,
                paid,
                trainset,
                check,
            )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("case", choices=("seal", *TEST))
    cli.add_argument("--seed", type=int)
    cli.add_argument("--arm", choices=ARMS)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    main(args.archive.resolve(), args.case, args.check, args.seed, args.arm)
