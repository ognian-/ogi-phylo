"""Re-score the sealed sign forecasts on externally verified proof budgets."""

import argparse
from pathlib import Path

import geo_panel as ep
from construct_spectral import SEED
from construct_spectral_grade import contrasts, endpoint, evaluate, extract
from construct_spectral_model import CAPS
from frontier_actions import digest, read, require


def grade(q, check):
    root = q / "spectral"
    freeze = read(root / "freeze.json")
    ep.require_pins(root, freeze["files"])
    folder = q / "policy" / str(SEED)
    proofs = extract(folder / "proof.tsv", ("case", "candidate_id", "method", "cap"))
    owners = extract(folder / "history.tsv", ("case", "candidate_id", "method"))
    predictions = extract(
        root / "predictions.tsv", ("case", "candidate_id", "method", "model")
    )
    rows = []
    for cap in CAPS:
        values = {}
        for key, r in owners.items():
            entry = proofs[(*key, str(cap))]
            foldername = folder / entry["owner_path"]
            require(
                entry["source_sha"] == r["source_sha"]
                and entry["witness_sha"] == r["witness_sha"]
                and entry["witness"] == r["method"]
                and digest(foldername / "proof.txt") == entry["sha256"]
                and digest(foldername / "verify.stdout") == entry["verify_sha"],
                "unmatched proof",
            )
            values[key] = endpoint(entry["lower"])
            require(
                (entry["status"] == "verified") == (values[key] is not None),
                "unverified floor",
            )
        rows.extend(contrasts(values, predictions, f"budget{cap}", cap))
    scores = evaluate(rows)
    files = [
        root / "freeze.json",
        Path(__file__),
        Path(__file__).with_name("construct_spectral_grade.py"),
        folder / "history.tsv",
        folder / "proof.tsv",
    ]
    outputs = {"contrasts.tsv": ep.tsv(rows), "scores.tsv": ep.tsv(scores)}
    outputs["check.json"] = ep.encode(
        {
            "inputs": {str(p): digest(p) for p in files},
            "files": {k: ep.sha(v) for k, v in outputs.items()},
        }
    )
    ep.publish(root / "budgets", outputs, check)
    print(outputs["scores.tsv"].decode())


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    grade(args.archive.resolve(), args.check)
