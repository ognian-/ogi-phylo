"""Compare the ordered-pair operator to the registered one-step incidence."""

import argparse
from pathlib import Path

import geo_panel as ep
from construct_spectral_grade import extract
from frontier_actions import digest, read
from reach_spectral import GEOMETRY
from reach_spectral_grade import (
    disagreements,
    interval,
    losses,
    select,
    summary,
    verify,
)


def main(q, check):
    root = q / "spectral/paired"
    files = root / "manifest.json"
    frozen = read(files)
    ep.require_pins(root, frozen["inputs"])
    ep.require_pins(root, frozen["files"])
    group, actual, _, policies, pins = verify(q)
    pins[str(files)] = digest(files)
    for path in (Path(__file__), Path(__file__).with_name("reach_spectral_grade.py")):
        pins[str(path)] = digest(path)
    pred = extract(root / "predictions.tsv", ("case", "method", "model"))
    trial = extract(root / "decisions.tsv", ("case", "model"))
    selected = list(select(group, actual, trial))
    changes = []
    for target in ("search4", "utility"):
        for m in GEOMETRY:
            difference = []
            switched = []
            for c in group:
                old = policies[c, m][target]
                new = trial[c, m][target]
                if old != new:
                    switched.append(c)
                difference.append(
                    round(actual[c, old][target] - actual[c, new][target], 8)
                )
            lo, hi = interval(difference)
            changes.append(
                {
                    "target": target,
                    "model": m,
                    "changed": len(switched),
                    "win": sum(d > 0 for d in difference),
                    "tie": len(switched) - sum(d != 0 for d in difference),
                    "loss": sum(d < 0 for d in difference),
                    "saving": round(sum(difference), 8),
                    "lo": lo,
                    "hi": hi,
                    "cases": ",".join(switched),
                }
            )
    out = {
        "summary.tsv": ep.tsv(list(summary(selected))),
        "losses.tsv": ep.tsv(list(losses(group, actual, pred))),
        "disagreements.tsv": ep.tsv(list(disagreements(group, selected))),
        "changes.tsv": ep.tsv(changes),
    }
    out["check.json"] = ep.encode(
        {"inputs": pins, "files": {k: ep.sha(v) for k, v in out.items()}}
    )
    ep.publish(root / "grade", out, check)
    print(ep.sha(out["check.json"]))
    print(out["changes.tsv"].decode())


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    main(args.archive.resolve(), args.check)
