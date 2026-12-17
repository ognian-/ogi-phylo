"""Price immutable offers on distinct integer replacement panels and branch observations."""

import json

import numpy as np
from alternatives_dual import save
from construct_records_bank import decode
from foundry_face import digest, require
from stitches_dual_basis import cli
from turns_dual_survivors import menu


def points(root, tag):
    files = [root / (tag + ".points"), *sorted(root.glob(tag + ".*.points"))]
    return np.vstack([decode(f.read_bytes(), b"POINTS2") for f in files])[:, :667]


def panels(repairs, out):
    old = repairs / "branch"
    new = out.parent / "branch"
    train = points(old, "cross")
    near = points(old, "moves")
    known = set(map(tuple, np.vstack([train, near])))
    complete = points(new, "extent")
    extra = np.array([v for v in complete if tuple(v) not in known])
    require(
        len(known) == 60
        and len(extra) == 763
        and len(set(map(tuple, complete))) == 823,
        "distinct folds",
    )
    distant = decode((new / "distant.point").read_bytes(), b"POINTS2")[:, :667]
    require(tuple(distant[0]) not in set(map(tuple, complete)), "distant transfer")
    split = np.load(old / "priced.npz")["x"]
    fresh = np.load(new / "distant.npz")["x"]
    return {
        "train": train,
        "near": near,
        "other": extra,
        "distant": distant,
        "split": split,
        "fresh": fresh,
    }


def run(a):
    f = a.folder
    spec = json.loads((f / (a.name + ".lock")).read_bytes())
    require(
        spec["sha"] == digest(f / (a.name + ".json"))
        and spec["pool"] == digest(f / (a.name + ".pool")),
        "lock",
    )
    rows = json.loads((f / (a.name + ".pool")).read_bytes())
    A, B = menu(rows)
    data = panels(a.repairs, f)
    responses = {label: B[:, None] - A @ x.T for label, x in data.items()}
    for key in ["train", "near", "other", "distant"]:
        require(data[key].sum(axis=1).min() == 253, "628")
    roster = spec["roster"]
    require(
        json.loads((f / (a.name + ".json")).read_text()) == [rows[i] for i in roster],
        "union",
    )
    table = []
    for policy, order in {
        **spec["orders"],
        "pool": list(range(len(rows))),
        "selected": roster,
    }.items():
        for k in [1, 4, 8, 16, 32] if policy in spec["orders"] else [len(order)]:
            coverage = {}
            scores = {}
            for label, gaps in responses.items():
                best = gaps[order[:k]].max(axis=0)
                coverage[label] = int((best > 1e-6).sum())
                scores[label] = float(np.maximum(0, best).sum())
            table.append(
                {"arm": policy, "count": k, "coverage": coverage, "mass": scores}
            )
            if k in [8, 32] or k > 32:
                print(
                    policy,
                    k,
                    *coverage.values(),
                    round(scores["split"], 4),
                    round(scores["fresh"], 4),
                    flush=True,
                )
    save(
        f / (a.name + ".grade"),
        {
            "sha": spec["sha"],
            "scores": table,
            "sizes": {k: len(v) for k, v in data.items()},
        },
    )


if __name__ == "__main__":
    run(cli().parse_args())
