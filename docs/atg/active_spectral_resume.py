"""Resume the registered controller after a sampled menu contains no positive exchange.

A zero-size menu incurs the full scan, admits nothing and consumes its turn.
It adds no pricing witness to history. All nonempty turns call the frozen
generator, forecast and selection functions with the original random streams.
"""

import argparse
import resource
import time
from collections import Counter
from pathlib import Path

import numpy as np
from active_spectral import (
    BATCH,
    NCORE,
    SEEDS,
    STEPS,
    TEST,
    Solver,
    install,
    pin,
    prepare,
    rr,
    setup,
)
from active_spectral_run import ARMS, RICH, SEED, choose, freeze, predict, train
from frontier_actions import digest, read, require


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
        try:
            keys, meta, counts, X, _normal, p, piv, scan, adversary = prepare(
                gen, paid, bank, solution, model, seed, t, history, arm in RICH
            )
            y = predict(forecaster, X, arm, seed, t)
            ids = choose(y, meta, seed, t, arm, seen)
        except ValueError as exc:
            if str(exc) != str(("thin menu", 0)):
                raise
            keys, meta, counts = [], [], [None, NCORE * len(gen.groups), 0]
            X, p, piv, scan, adversary = (
                np.empty((0, 0)),
                None,
                0,
                time.process_time() - stage,
                0,
            )
            ids, y = [], np.empty(0)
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
        if chosen:
            solution = model.solve(bank)
        value, point, mass, pivots = solution
        if not chosen:
            pivots = 0
        require(
            value >= before - 1e-6 and min(bank.rows @ point - bank.rhs) > -1e-6,
            "nonmonotone",
        )
        records.append(
            {
                "t": t,
                "prior": before,
                "value": value,
                "price": float(X[ids, 0].mean()) if ids else None,
                "pivots": pivots,
                "face_pivots": piv,
                "counts": counts,
                "offered": len(keys),
                "selected": len(chosen),
                "new": int(np.sum(mass[-len(chosen) :] > 1e-8)) if chosen else 0,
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


def main(root, case, check, stream=None):
    lock = root / "spectral/freeze.json"
    require(lock.read_bytes() == freeze(root), "protocol")
    extension = rr.encode(
        {
            "previous": digest(lock),
            "controller": digest(Path(__file__)),
            "change": "Retain full scan debit and count an empty sampled menu as a completed turn with no row or witness added.",
        }
    )
    amend = root / "spectral/amendment.json"
    pin(amend, extension, check or amend.exists())
    dataset = train(root, case)
    bank, gen, paid = setup(root, case, True)
    base = Solver(bank)
    solution = base.solve(bank)
    basis = base.h.getBasis()
    prefix = root / "spectral/test" / case
    require(
        read(prefix / "start.json")["x"] == rr.sha(solution[1].astype("<f8").tobytes()),
        "basis",
    )
    for seed in [stream] if stream else SEEDS:
        random_order = np.random.default_rng(SEED + seed).permutation(ARMS)
        for policy in random_order:
            if not check and (prefix / str(seed) / policy / "timing.json").exists():
                continue
            run(root, case, seed, str(policy), bank, basis, gen, paid, dataset, check)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("case", choices=TEST)
    cli.add_argument("--seed", type=int)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    main(args.archive.resolve(), args.case, args.check, args.seed)
