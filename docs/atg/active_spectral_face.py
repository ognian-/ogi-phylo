"""Price mixtures of exchanged rows on a common old face, with full auxiliaries."""

import argparse
import time
from pathlib import Path

import geo_panel as ep
import numpy as np
from active_spectral import SEEDS, TEST, Solver, adverse, incidence, setup
from active_spectral_run import freeze
from frontier_actions import digest, read, require

POLICIES = ("rule", "direct", "spectral", "residual")
EPS = 1e-6


def audit(root, case, seed, arm, bank, basis, old, x, pins):
    src = root / "spectral/test" / case / str(seed) / arm
    paths = [src / "pick-0.json", src / "result.json"]
    pins.update({str(f): digest(f) for f in paths})
    p, r = map(read, paths)
    selected = p["actions"]
    keys = [p["keys"][i] for i in selected]
    A = incidence(keys, bank.columns)
    b = np.array([p["meta"][i][0] for i in selected])
    d = b - A @ x
    require(np.max(np.abs(d - np.array(p["X"])[selected, 0])) < 1e-7, "price linkage")
    t = r["records"][0]
    gain = t["value"] - old
    z = np.array(t["weights"])
    w = np.maximum(0, z)
    mass = w.sum()
    require(mass > 1e-8, "empty shadow")
    scale = w / mass
    mixture = A.T @ scale
    y, pivots = adverse(bank, basis, old, mixture, EPS)
    slack = b - A @ y
    signed = float(scale @ slack)
    dual = (gain - EPS) / mass
    require(signed >= dual - 1e-5 and signed <= scale @ d + 1e-6, "bracket")
    # Forecasting and analysis prices differ. The former challenges an
    # a priori average of sixteen candidates. This one challenges the
    # fitted batch's actual normalized dual after the refit.
    donor = {str(int(k)): float(y[k]) for k in np.flatnonzero(y > 1e-11)}
    witness = {
        "keys": keys,
        "weights": w.tolist(),
        "point": donor,
        "slack": slack.tolist(),
        "old": old,
    }
    return {
        "case": case,
        "seed": seed,
        "arm": arm,
        "gain": gain,
        "mass": mass,
        "start": float(scale @ d),
        "guarantee": dual,
        "priced": signed,
        "max_slack": float(max(slack)),
        "pivots": pivots,
    }, witness


def main(root, case, check, first=False):
    require((root / "spectral/freeze.json").read_bytes() == freeze(root), "protocol")
    tick = time.process_time()
    bank, _, _ = setup(root, case, True)
    solver = Solver(bank)
    solution = solver.solve(bank)
    basis = solver.h.getBasis()
    prefix = read(root / "spectral/test" / case / "start.json")
    require(abs(prefix["value"] - solution[0]) < 1e-7, "prefix")
    pins = {str(Path(__file__)): digest(Path(__file__))}
    rows = []
    evidence = {}
    for seed in SEEDS[:1] if first else SEEDS:
        for arm in POLICIES:
            row, w = audit(root, case, seed, arm, bank, basis, *solution[:2], pins)
            rows.append(row)
            evidence[f"{seed}-{arm}"] = w
            print(
                case,
                seed,
                arm,
                row["guarantee"],
                row["priced"],
                time.process_time() - tick,
                flush=True,
            )
    data = {"prices.tsv": ep.tsv(rows), "witnesses.json": ep.encode(evidence)}
    data["check.json"] = ep.encode(
        {"inputs": pins, "files": {k: ep.sha(v) for k, v in data.items()}}
    )
    ep.publish(root / "spectral" / ("first" if first else "face") / case, data, check)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("case", choices=TEST)
    cli.add_argument("--check", action="store_true")
    cli.add_argument("--first", action="store_true")
    args = cli.parse_args()
    main(args.archive.resolve(), args.case, args.check, args.first)
