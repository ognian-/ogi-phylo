"""Measure standalone path exclusions and export every additional E4 or higher exclusion."""

import argparse
import json
from pathlib import Path

import numpy as np
from horizons_branch_mask import wire
from horizons_branch_roster import domain
from horizons_paths import layer_points, native, read, require


def violations(rows, X):
    A = np.zeros((len(rows), X.shape[1]), np.int64)
    rhs = []
    for i, r in enumerate(rows):
        for j, c in r["terms"]:
            A[i, j] = c
        rhs.append(r["rhs"])
    return (X @ A.T) < np.array(rhs)[None, :]


def run(j, h, z, anchor):
    r = h / "branch"
    x = layer_points(j, anchor)
    first = np.stack(list(x.values()))
    require(len(first) == 61, "E3 + E4")
    broad = domain(j / "branch")[:, :667]
    X = np.vstack([first, broad])
    groups = read(r / "roster.json")
    panel = {"E3": np.arange(3), "E4": np.arange(3, 61), "broad": np.arange(61, len(X))}
    panel.update(
        {k: np.array(groups[k]) + 61 for k in ["pool", "test", "late", "e5", "other"]}
    )
    arms = {k: read(r / (k + ".json")) for k in ["masked", "repriced", "marked"]}
    arms.update(
        {
            k: read(z / (k + ".json"))
            for k in ["main", "main-min", "count", "price", "e5", "hotlp", "live"]
        }
    )
    arms["incumbent"] = arms["masked"] + arms["repriced"] + arms["marked"]
    require(len(arms["incumbent"]) == 68, "native start")
    for row in arms["live"]:
        row["layer"] = 4
        row["id"] = groups["live"][row["id"]]
        require(violations([row], x[4, row["id"]][None, :])[0, 0], "live target")
    old = violations(arms["incumbent"], X).any(axis=1)
    pending = ~old
    extra = []
    report = []
    for k in ["live", "main-min"]:
        for i, row in enumerate(arms[k]):
            hits = violations([row], X)[:, 0]
            new = hits & pending
            if np.any(new):
                extra.append(row)
                report.append(
                    {
                        "arm": k,
                        "id": i,
                        "E4": np.flatnonzero(new[3:61]).tolist(),
                        "broad": int(new[61:].sum()),
                    }
                )
                pending[new] = False
    arms["bonus"] = extra
    arms["total"] = arms["incumbent"] + extra
    pool = violations(arms["e5"], X)
    rest = pending.copy()
    keep = []
    while np.any(pool[rest]):
        winner = int(np.argmax(pool[rest].sum(axis=0)))
        keep.append(winner)
        rest[pool[:, winner]] = False
    arms["bonus5"] = [arms["e5"][i] for i in keep]
    arms["full"] = arms["total"] + arms["bonus5"]
    candidate = arms["incumbent"] + arms["live"] + arms["main-min"] + arms["e5"]
    require(
        np.array_equal(
            violations(candidate, X).any(axis=1),
            violations(arms["full"], X).any(axis=1),
        ),
        "post-selection changed panel",
    )
    start = 4950 + len(arms["total"])
    (z / "bonus5.json").write_text(json.dumps(arms["bonus5"], sort_keys=True))
    (z / "bonus5.txt").write_text(
        "".join(native(row, start + i) for i, row in enumerate(arms["bonus5"]))
    )
    print("supplement", keep, flush=True)
    summary = {}
    for k, v in arms.items():
        score = violations(v, X).any(axis=1)
        result = {a: int(score[g].sum()) for a, g in panel.items()}
        result["added"] = int((score & ~old).sum())
        print(k, len(v), result, flush=True)
        summary[k] = result
    print(report, flush=True)
    (z / "bonus.json").write_text(json.dumps(extra, sort_keys=True))
    (z / "bonus.txt").write_text(
        "".join(
            f"topology_certify_hybrid S ordinal={5018 + i} " + wire(q) + "\n"
            if "masks" in q
            else native(q, 5018 + i)
            for i, q in enumerate(extra)
        )
    )
    (z / "transfer.json").write_text(
        json.dumps({"arms": summary, "new": report, "supplement": keep}, indent=1)
    )


if __name__ == "__main__":
    a = argparse.ArgumentParser(description=__doc__)
    for k in ("prior", "archive", "out", "anchor"):
        a.add_argument(k, type=Path)
    p = a.parse_args()
    run(p.prior, p.archive, p.out, p.anchor)
