"""Post-hoc diagnostics. Keep these out of training and held aggregates."""

import csv
import sys
from pathlib import Path

import numpy as np
from retention_grade import check, inspect
from retention_sheaf import export_model, fit
from retention_trials import read, trial


def main(folder):
    plan = read(folder / "PLAN.json")
    with (folder / "train.tsv").open() as stream:
        samples = list(csv.DictReader(stream, delimiter="\t"))
    x = np.array([[int(r[f"f{j}"]) for j in range(28)] for r in samples])
    check(np.array_equal(x[:, 14], x[:, 25]) and not x[:, 24].any(), "drift support")
    x[:, 12:24] = 0
    x[:, 25:] = 0
    y = [[int(r[f"s{j}"]) for j in range(1, 5)] for r in samples]
    model = fit(
        x,
        y,
        [r["case"] for r in samples],
        weights=[1 / int(r["samples"]) for r in samples],
    )
    check(
        export_model(model) == read(folder / "frozen.json")["tokens"]["direct"],
        "drift-only token",
    )
    print("Adding only f24 gives the same direct token.")

    # Only nonzero late held intervention. Explore the remaining eligible right.
    case = "route7-014"
    run = trial(folder, plan, case, "extra2b", actions=[2, 0, 1], batch=1)
    records = {
        a: inspect(run.parent / a)
        for a in ("hold", "draw0a", "draw1a", "draw2a", "extra2b")
    }
    for a in ("draw2a", "extra2b"):
        _, pre, panels = records[a]
        _, original, skip = records["draw1a"]
        check(
            original == pre
            and skip[:2] == panels[:2]
            and all(skip[2][k] == panels[2][k] for k in ("pairs", "rights")),
            a,
        )
    print("arm marks s1 s2 s3 s4 checked gap lower proofs source_sha256 literal_sha256")
    for a, (r, _, panels) in records.items():
        d = read(run.parent / a / "RESULT.json")
        print(
            a,
            [x["mark"] for x in panels],
            *[
                r[x]
                for x in ("s1", "s2", "s3", "s4", "checked", "gap", "lower", "proofs")
            ],
            d["grammar"]["source_sha256"],
            d["best_checked"]["literal_sha256"],
        )


if __name__ == "__main__":
    main(Path(sys.argv[1]).resolve())
