"""Prefix-only simulation collateral for the deterministic selection control.

Assign a temporary local code to each projected topology. Store its canonical
digest, its cost and all shared-donor rollouts before joining any outcomes.
"""

import argparse
from pathlib import Path

import geo_work as g
import numpy as np
from diverge_donor import scenarios
from diverge_exact import outcomes
from diverge_labels_lock import ACTIONS, fresh, prior
from diverge_labels_prefix import named_topology
from geo_hull import Messages
from geo_panel import decode
from geometry_forecast import support
from realize_geometry import Literal
from realize_trials import assignment


def audit(record, weights, codes):
    """Slow control using materialized child states and full support pricing."""
    _, x, prefix, offers = decode(record)
    bank = Messages(x)
    scores = bank.cost.ravel()
    for i, (r, b, key, graft, p) in enumerate(scenarios(prefix, bank)):
        g.require(weights[i] == p, "mass")
        fixed = (
            np.log2(np.frombuffer(key, dtype=np.uint8)).astype(int) if graft else None
        )
        tree, states, top, cost = assignment(x, r, b, fixed)

        def pack(row):
            return (1 << row).astype(np.uint8).tobytes()

        donor = Literal(r, b, pack(top), tuple(pack(states[t]) for t in tree[:8]), cost)
        g.require(donor.genome == key, "top binding")
        for j, a in enumerate(ACTIONS):
            legal = support(prefix + offers[a] + [donor])
            k = codes[i, j]
            g.require(
                k in legal and scores[k] == scores[legal].min(),
                "illegal or nonoptimal response",
            )


def run(q, check):
    root = q / "labels"
    pin = g.read(root / "prefix_lock.json")
    sources = (
        "diverge_exact.py",
        "diverge_donor.py",
        "diverge_labels_prefix.py",
        "diverge_labels_scenarios.py",
        "geo_hull.py",
        "realize_geometry.py",
        "realize_trials.py",
    )
    manifest = {
        "source": {s: g.digest(Path(__file__).with_name(s)) for s in sources},
        "prefix": g.digest(root / "prefix_lock.json"),
        "files": {},
    }
    for split, n, build in (("train", 180, prior), ("test", 240, fresh)):
        path = root / f"{split}_prefix.tsv"
        g.require(g.digest(path) == pin["files"][path.name], "prediction drift")
        prior_rows = {(e["uid"], e["candidate_id"]): e for e in g.tsv(path)}
        rows = []
        words = []
        for i, rec in enumerate(build(q)):
            w, codes = outcomes(rec)
            g.require(codes.shape == (50, 12) and len(w) == 50, "scenario count")
            if i < 4:
                audit(rec, w, codes)
            x = rec["data"]
            uid = rec["uid"]
            tried = {int(prior_rows[uid, a]["code"]) for a in ACTIONS}
            for k in sorted(set(map(int, codes.ravel())) | tried):
                words.append({"uid": uid, "code": k, "topology": named_topology(x, k)})
            for scenario, (p, v) in enumerate(zip(w, codes, strict=True)):
                rows.append(
                    {
                        "uid": uid,
                        "scenario": scenario,
                        "probability": format(p, ".17g"),
                        **dict(zip(ACTIONS, v, strict=True)),
                    }
                )
        g.require(len(rows) == 50 * n, "missing forecasts")
        for name, data in (("cases", rows), ("words", words)):
            out = root / f"{split}_{name}.tsv"
            g.store(out, g.table(data), check)
            manifest["files"][out.name] = g.digest(out)
        print(split, len(rows), len(words), flush=True)
    file = root / "scenarios.json"
    g.store(file, g.encode(manifest), check)
    print(g.digest(file))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    parser.add_argument("--check", action="store_true")
    a = parser.parse_args()
    run(a.archive.resolve(), a.check)
