"""Refit after removing all initially unpaid swaps, holding later choices fixed."""

import argparse
from pathlib import Path

import geo_panel as ep
import numpy as np
from active_spectral import SEEDS, TEST, Solver, inputs, install, rr
from active_spectral_face import POLICIES
from frontier_actions import digest, read, require


def run(root, check):
    pins = {str(Path(__file__)): digest(Path(__file__))}
    rows = []
    for case in TEST:
        initial = inputs(root, case, True)[0]
        pins[str(initial)] = digest(initial)
        old = rr.banks.load(initial)
        s = Solver(old)
        value, *_ = s.solve(old)
        basis = s.h.getBasis()
        seed = SEEDS[0]
        for arm in POLICIES:
            f = root / "spectral/test" / case / str(seed) / arm / "result.json"
            pins[str(f)] = digest(f)
            log = read(f)
            pos = []
            for stage in log["records"]:
                pos.extend(stage["weights"][len(pos) :])
            paid = np.array(pos) > 1e-8
            used = np.array(log["records"][-1]["weights"]) > 1e-8
            require(len(paid) == len(log["added"]), "ancestry")
            model = Solver(old, basis)
            bill = {
                tuple(js): b
                for (js, b), keep in zip(log["added"], paid, strict=True)
                if keep
            }
            trial = install(model, old, bill)
            trimmed, _, _, iterations = model.solve(trial)
            full = log["records"][-1]["value"]
            require(value - 1e-6 <= trimmed <= full + 1e-6, "numerical refit")
            rows.append(
                {
                    "case": case,
                    "seed": seed,
                    "arm": arm,
                    "total": len(pos),
                    "birth": int(sum(paid)),
                    "end": int(sum(used)),
                    "late": int(sum(used & ~paid)),
                    "full": full,
                    "trimmed": trimmed,
                    "loss": full - trimmed,
                    "pivots": iterations,
                }
            )
            print(rows[-1], flush=True)
    data = ep.tsv(rows)
    ep.publish(
        root / "spectral/delay",
        {
            "refit.tsv": data,
            "check.json": ep.encode({"inputs": pins, "table": ep.sha(data)}),
        },
        check,
    )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.archive.resolve(), args.check)
