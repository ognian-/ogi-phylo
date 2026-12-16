"""Exploratory application of locked gain coefficients to extra neutral pairs."""

import argparse
from pathlib import Path

import geo_panel as ep
from construct_spectral_grade import extract
from frontier_actions import digest, read, require
from resume_spectral import MODELS, predict
from resume_spectral_data import MENU, SEED, assemble
from resume_spectral_grade import verify


def extend(q, pins):
    root = q / "spectral"
    donors = extract(root / "donors.tsv", ("case", "method"))
    offers = extract(root / "unseen.tsv", ("case",))
    entries = {}
    for (c,), r in offers.items():
        passive = donors[c, "neutral"]
        pair = {"neutral": {**passive, "cost": int(passive["work"])}}
        if r["status"] == "offer":
            # Use active for acquisition-only's existing active -> window mapping.
            # External proposals have no native proposal work. Only grade gain.
            pair["active"] = {
                "donor": r["child"],
                "price": r["price"],
                "cost": 0,
                "sha": r["child_sha"],
            }
        entries[c] = pair
    features = assemble(q, entries, SEED, pins)
    return {
        (r["case"], r["model"]): r["gain"]
        for r in predict(features, read(root / "freeze.json")["model"])
        if r["method"] == "active"
    }


def main(q, check):
    cases, pred, actual, paid, pins = verify(q)
    pins[str(Path(__file__))] = digest(Path(__file__))
    extra = extend(q, pins)
    require(len(extra) == len(paid) * len(MODELS), "extra coverage")
    details = []
    summary = []
    for m in MODELS:
        part = []
        for c in cases:
            a = max(MENU, key=lambda a: float(pred[c, a, m]["gain"]))
            old = float(pred[c, a, m]["gain"])
            trial = extra.get((c, m))
            use = trial is not None and trial > old
            before = actual[c, a]["score"]
            score = int(paid[c,]["score"]) if use else before
            work = int(paid[c,]["work"]) if use else actual[c, a]["charge"]
            part.append(
                {
                    "case": c,
                    "model": m,
                    "previous": a,
                    "gain": old,
                    "extra": trial,
                    "change": int(use),
                    "before": before,
                    "score": score,
                    "saving": before - score,
                    "work": work,
                }
            )
        details.extend(part)
        summary.append(
            {
                "model": m,
                **{
                    k: sum(r[k] for r in part)
                    for k in ("before", "score", "saving", "work", "change")
                },
                "win": sum(r["saving"] > 0 for r in part),
                "tie": sum(r["saving"] == 0 and r["change"] for r in part),
                "loss": sum(r["saving"] < 0 for r in part),
            }
        )
    out = {"changes.tsv": ep.tsv(details), "summary.tsv": ep.tsv(summary)}
    out["check.json"] = ep.encode(
        {"inputs": pins, "files": {k: ep.sha(v) for k, v in out.items()}}
    )
    ep.publish(q / "spectral/transfer", out, check)
    print(out["summary.tsv"].decode())


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    main(args.archive.resolve(), args.check)
