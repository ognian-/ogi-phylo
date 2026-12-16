"""Exploratory one-point downside override of a proof-aware first choice."""

import argparse
import json
from pathlib import Path

import numpy as np

import geo_panel as ep
from directed_geometry import check
from phase_policy_choice import parse
from phase_spectral import METHODS, SCALE


def choose(score, proof, risk, mass):
    baseline = min(range(len(score)), key=lambda a: (score[a], -proof[a], a))
    eligible = [a for a in range(len(score)) if score[a] <= score[baseline] + mass]
    adjusted = [SCALE * int(score[a]) + int(risk[a]) for a in range(len(score))]
    best = min(eligible, key=lambda a: (adjusted[a], score[a], -proof[a], a))
    chosen = best if adjusted[best] < adjusted[baseline] else baseline
    return baseline, chosen, len(eligible)


def lock(q, verify):
    root = q / "policy"
    meta = json.loads((root / "freeze.json").read_bytes())
    ep.require_pins(root, meta["models"])
    rows = []
    for case in meta["cases"]:
        base = parse(root / "proof" / (case + ".model"))
        score = base.weight @ base.prices[:, :, -1]
        proof = base.weight @ base.proof
        mass = int(base.weight.sum())
        for key in ("proof", *METHODS):
            p = parse(root / key / (case + ".model"))
            check(
                all(
                    np.array_equal(getattr(p, name), getattr(base, name))
                    for name in ("prices", "proof", "weight")
                ),
                "unaligned actions",
            )
            risk = p.weight @ p.risk
            baseline, a, n = choose(score, proof, risk, mass)
            rows.append(
                {
                    "case": case,
                    "method": key,
                    "eligible": n,
                    "base": meta["actions"][baseline],
                    "choice": meta["actions"][a],
                    "penalty": int(score[a] - score[baseline]) / mass,
                    "downside_drop": int(risk[baseline] - risk[a]) / mass / SCALE,
                }
            )
    files = {"choices.tsv": ep.tsv(rows)}
    info = {
        "scope": "Exploratory after dispatch. No outcome inputs. One call, all 64 founders. Compare verified score, proof coverage and charged branch work.",
        "rule": "Best expected cost with proof tiebreak. Switch within one expected point only for a strictly smaller expected cost plus downside. No tuning.",
        "inputs": ep.pins(root, ["freeze.json"]),
        "sources": ep.pins(
            ep.SOURCE, ["phase_spectral_veto.py", "phase_policy_choice.py"]
        ),
        "files": {k: ep.sha(v) for k, v in files.items()},
    }
    files["freeze.json"] = ep.encode(info)
    ep.publish(q / "spectral/veto", files, verify)
    print(ep.sha(files["freeze.json"]))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    lock(args.archive.resolve(), args.check)
