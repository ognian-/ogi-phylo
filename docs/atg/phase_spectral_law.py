"""Exploratory forecast-only exposure diagnostic, with no ledger access."""

import argparse
import json
from pathlib import Path

import numpy as np

import geo_panel as ep
from directed_geometry import check
from phase_policy_choice import criteria, parse
from phase_spectral import METHODS, SCALE


def diagnostics(q):
    lock = json.loads((q / "spectral/freeze.json").read_bytes())
    ep.require_pins(q / "spectral", lock["files"])
    ep.require_pins(q / "temporal", lock["inputs"])
    with np.load(q / "spectral/uncertainty.npz") as f:
        risks = dict(f)
    with np.load(q / "temporal/prices.npz") as f:
        weights, path = f["weights"], f["depth_path"]
    cost = path[..., -1]
    regret = cost - cost.min(axis=2, keepdims=True)
    truth = np.maximum(0, regret - risks["center"][:, None])
    check(np.array_equal(np.rint(truth * SCALE), risks["direct"]), "direct mismatch")
    rows = []
    for i, w in enumerate(weights):
        prefix = path[i, :, -1, :3]
        compatible = (prefix[:, None, :] == prefix[None, :, :]).all(axis=-1)
        posterior = compatible * w[None]
        posterior /= posterior.sum(axis=1, keepdims=True)
        for key in METHODS:
            z = risks[key][i] / SCALE
            mean = w @ z
            post = posterior @ z
            rows.append(
                {
                    "case": f"test-{i:03}",
                    "model": key,
                    "risk": mean.mean(),
                    "prior_loss": (w @ ((truth[i] - mean) ** 2)).mean(),
                    "prior_excess": ((mean - w @ truth[i]) ** 2).mean(),
                    "hold_loss": (w @ ((truth[i] - post) ** 2)).mean(),
                    "hold_excess": (w @ ((post - posterior @ truth[i]) ** 2)).mean(),
                }
            )
    summary = []
    for key in METHODS:
        summary.append(
            {
                "model": key,
                **{
                    k: round(
                        float(np.mean([r[k] for r in rows if r["model"] == key])), 9
                    )
                    for k in list(rows[0])[2:]
                },
            }
        )
    return summary


def exposure(q):
    # Recompute the first decision with and without proof estimates. Keep all
    # score-optimal actions, with the expected-call tiebreak for Bellman.
    rows = []
    for use_bellman in (False, True):
        for use_proof in (False, True):
            totals = {
                "tied": 0,
                "risk_varies": 0,
                "spectral_changes_order": 0,
                "spectral_differs_direct": 0,
            }
            for i in range(64):
                name = f"test-{i:03}.model"
                p, d = (
                    parse(q / "policy" / key / name) for key in ("spectral", "direct")
                )
                check(
                    np.array_equal(p.prices, d.prices)
                    and np.array_equal(p.proof, d.proof)
                    and np.array_equal(p.slots, d.slots),
                    "unaligned menu",
                )
                first = criteria(p, use_bellman)
                clipped = [j for j, v in enumerate(first) if v == min(first)]
                if use_proof:
                    util = p.weight @ p.proof
                    clipped = [j for j in clipped if util[j] == max(util[clipped])]
                spectral = p.weight @ p.risk
                direct = d.weight @ d.risk
                totals["tied"] += int(len(clipped) > 1)
                totals["risk_varies"] += int(np.ptp(spectral[clipped]) > 0)
                picked = min(clipped, key=spectral.__getitem__)
                totals["spectral_changes_order"] += int(picked != clipped[0])
                totals["spectral_differs_direct"] += int(
                    picked != min(clipped, key=direct.__getitem__)
                )
            rows.append(
                {"bellman": int(use_bellman), "proof": int(use_proof), **totals}
            )
    return rows


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    base = args.archive.resolve()
    files = {
        "law.tsv": ep.tsv(diagnostics(base)),
        "exposure.tsv": ep.tsv(exposure(base)),
    }
    ep.publish(base / "spectral", files, args.check)
    for result in files.values():
        print(result.decode())
