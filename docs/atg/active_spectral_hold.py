"""Interventional grade on new common menus before policy paths diverge."""

import argparse
import time
from pathlib import Path

import numpy as np
from active_spectral import BATCH, SEEDS, TEST, Solver, install, pin, prepare, rr, setup
from active_spectral_run import ARMS, EVAL, freeze, predict, train
from active_spectral_train import probe
from frontier_actions import read, require


def main(root, case, check):
    require((root / "spectral/freeze.json").read_bytes() == freeze(root), "protocol")
    tic = time.process_time()
    start, gen, paid = setup(root, case, True)
    first = Solver(start)
    first.solve(start)
    base = Solver(start, first.h.getBasis())
    initial = base.solve(start)
    trainset = train(root, case)
    folder = root / "spectral/hold" / case
    if not check:
        folder.mkdir(parents=True)
    for seed in SEEDS:
        keys, meta, counts, X, _, _, _, _, _ = prepare(
            gen, paid, start, initial, base, seed, 0, [], True
        )
        require(len(keys) >= EVAL + BATCH, "scope")
        rng = np.random.default_rng(seed + 1551)
        order = rng.permutation(len(keys))
        order = order[np.argsort(-X[order, 0], kind="stable")]
        probes = [int(rng.choice(chunk)) for chunk in np.array_split(order, EVAL)]
        suffix = [int(i) for i in order if i not in probes][:BATCH]
        offers = {keys[i]: meta[i][0] for i in probes}
        background = {keys[i]: meta[i][0] for i in suffix}
        require(not (set(offers) & set(background)), "label contamination")
        predictions = {}
        for arm in ARMS:
            p = root / "spectral/test" / case / str(seed) / arm / "pick-0.json"
            log = read(p)
            xu = X[:, :13] if arm == "no_face" else X
            pred = predict(trainset, xu, arm, seed, 0)
            require(
                [list(k) for k in keys] == log["keys"]
                and np.allclose(pred, log["forecast"], atol=1e-8, rtol=0.0),
                "forecast drift",
            )
            predictions[arm] = pred[probes].tolist()
        pin(
            folder / f"probes-{seed}.json",
            rr.encode(
                {
                    "probes": probes,
                    "suffix": suffix,
                    "counts": counts,
                    "forecast": predictions,
                    "X": X[probes].tolist(),
                }
            ),
            check,
        )
        a = probe(Solver(start, base.h.getBasis()), start, initial, offers)
        model = Solver(start, base.h.getBasis())
        bank = install(model, start, background)
        stage = model.solve(bank)
        b = probe(Solver(bank, model.h.getBasis()), bank, stage, offers)
        pin(
            folder / f"grade-{seed}.json",
            rr.encode(
                {
                    "immediate": a.tolist(),
                    "delayed": b.tolist(),
                    "prior": initial[0],
                    "end": stage[0],
                }
            ),
            check,
        )
        print(
            case,
            seed,
            initial[0],
            stage[0],
            np.sum(a[:, 0] > 1e-7),
            np.sum(b[:, 0] > 1e-7),
            round(time.process_time() - tic, 3),
            flush=True,
        )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("case", choices=TEST)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    main(args.archive.resolve(), args.case, args.check)
