"""Intervene twice for each historical single exchange, keeping a disjoint suffix fixed."""

import argparse
import time
from pathlib import Path

import numpy as np
from active_spectral import (
    BATCH,
    TRAIN,
    TRIAL,
    Solver,
    install,
    pin,
    prepare,
    rr,
    setup,
    source_pins,
)
from frontier_actions import digest, require

HISTORY = {"d6": 4, "d10": 4, "d2": 4, "d8": 1}
SEED = 1231999


def probe(solver, bank, solution, offers):
    start = solution[0]
    basis = solver.h.getBasis()
    results = []
    for key, b in offers.items():
        trial = install(solver, bank, {key: b})
        v, x, w, n = solver.solve(trial)
        require(
            v >= start - 1e-6 and min(trial.rows @ x - trial.rhs) >= -1e-6, "single row"
        )
        results.append([max(0.0, v - start), max(0.0, float(w[-1])), n])
        solver.h.deleteRows(1, np.array([len(bank.rhs)], dtype=np.int32))
        solver.h.setBasis(basis)
    return np.array(results)


def train(root, case, check):
    tic = time.process_time()
    folder = root / "spectral/train" / case
    if not check:
        folder.mkdir(parents=True)
    inputs = source_pins(root, case, False)
    inputs[str(Path(__file__))] = digest(Path(__file__))
    pin(
        folder / "plan.json",
        rr.encode(
            {
                "sources": inputs,
                "seed": SEED,
                "rounds": HISTORY[case],
                "queries": TRIAL,
                "suffix": BATCH,
            }
        ),
        check,
    )
    bank, gen, paid = setup(root, case, False)
    model = Solver(bank)
    solution = model.solve(bank)
    history = []
    records = []
    for t in range(HISTORY[case]):
        keys, meta, counts, X, _normal, _p, piv, _, _ = prepare(
            gen, paid, bank, solution, model, SEED, t, history, True
        )
        rng = np.random.default_rng(SEED + t)
        require(len(keys) >= TRIAL + BATCH, "scope")
        # A stratified sample of current-price ranks with random tie breaks.
        order = rng.permutation(len(keys))
        order = order[np.argsort(-X[order, 0], kind="stable")]
        probes = [int(rng.choice(chunk)) for chunk in np.array_split(order, TRIAL)]
        remaining = [int(i) for i in order if i not in probes]
        suffix = remaining[:BATCH]
        offers = {keys[i]: meta[i][0] for i in probes}
        background = {keys[i]: meta[i][0] for i in suffix}
        require(not (set(offers) & set(background)), "label contamination")
        pin(
            folder / f"choice-{t}.json",
            rr.encode(
                {
                    "case": case,
                    "t": t,
                    "X": X[probes].tolist(),
                    "keys": [keys[i] for i in probes],
                    "meta": [meta[i] for i in probes],
                    "suffix": list(background.items()),
                    "before": solution[0],
                    "counts": counts,
                    "adverse_pivots": piv,
                }
            ),
            check,
        )
        before = probe(Solver(bank, model.h.getBasis()), bank, solution, offers)
        start = solution[0]
        paid.update({j: key for j, key in enumerate(background, len(bank.rhs))})
        bank = install(model, bank, background)
        solution = model.solve(bank)
        after = probe(Solver(bank, model.h.getBasis()), bank, solution, offers)
        records.append(
            {
                "case": case,
                "t": t,
                "X": X[probes].tolist(),
                "immediate": before.tolist(),
                "delayed": after.tolist(),
                "prior": start,
                "end": solution[0],
            }
        )
        print(
            case,
            t,
            start,
            solution[0],
            np.sum(before[:, 0] > 1e-7),
            np.sum(after[:, 0] > 1e-7),
            round(time.process_time() - tic, 3),
            flush=True,
        )
    pin(folder / "labels.json", rr.encode(records), check)
    if not check:
        pin(folder / "cpu", str(time.process_time() - tic).encode())


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("case", choices=TRAIN)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    train(args.archive.resolve(), args.case, args.check)
