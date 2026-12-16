"""Generate proxy trajectories from physical prefix literals only."""

import argparse
import json
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path

import numpy as np

import flow_predict
import geo_panel as ep
import response_audit_predict as fast
import survive_predict as sp
from directed_geometry import check

PRIOR = "atg-response.ipIBLdJA"
SEED = 7719309
SIZE = 96
SOURCES = [
    "adapt_spectrum_menu.py",
    "response_audit_predict.py",
    "response_audit_bank.py",
    "response_intervene_bits.py",
    "frontier_trials.py",
    "diverge_donor.py",
    "geo_panel.py",
    "survive_predict.py",
    "flow_predict.py",
    "realize_geometry.py",
    "realize_trials.py",
    "diverge_labels_prefix.py",
    "geo_hull.py",
]


def measure(job):
    rec = ep.capture(job)
    weights, codes, scores = fast.preview(rec)
    direct = np.array([list(u.values()) for u in sp.features(rec["row"])], float)
    row = {
        "case": rec["row"]["case"],
        **{k: rec[k] for k in ("uid", "obs", "prefix_key")},
        "literals": ep.sha(ep.encode(rec["literals"])),
    }
    return row, weights, codes, scores, direct


def run(q, verify):
    source = q / "fresh/physical"
    manifest = (source / "test.jsonl").read_bytes()
    with ProcessPoolExecutor(2) as pool:
        output = list(
            pool.map(
                measure, [(source, SEED, json.loads(s)) for s in manifest.splitlines()]
            )
        )
    cases = [row[0] for row in output]
    check([r["case"] for r in cases] == [f"test-{n:03}" for n in range(SIZE)], "cases")
    earlier = sp.read_rows(q.parent / PRIOR / "intervene/cases.tsv")
    check(
        all(
            len({r[k] for r in earlier + cases}) == len(earlier) + SIZE
            for k in ("uid", "obs", "prefix_key")
        ),
        "repeated founder",
    )
    arrays = {
        k: np.stack([r[i] for r in output])
        for i, k in enumerate(("weights", "codes", "scores", "direct"), 1)
    }
    files = {"cases.tsv": ep.tsv(cases), "preview.npz": flow_predict.binary(**arrays)}
    files["menu.json"] = ep.encode(
        {
            "files": {k: ep.sha(v) for k, v in files.items()},
            "manifest": ep.sha(manifest),
            "source": ep.pins(ep.SOURCE, SOURCES),
            "seed": SEED,
            "n": SIZE,
        }
    )
    ep.publish(q / "spectrum", files, verify)
    print(ep.sha(files["menu.json"]))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("q", type=Path)
    cli.add_argument("--verify", action="store_true")
    args = cli.parse_args()
    run(args.q.resolve(), args.verify)
