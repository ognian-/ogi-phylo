"""Audit exact incremental payments and quantify proposal-order sensitivity."""

import json

import numpy as np
from alternatives_dual import save
from bundles_integer import UNIT
from foundry_face import digest, require
from repairs_dual_leaf import leaves, value
from scipy import sparse
from stitches_dual_basis import cli
from stitches_dual_grade import panels
from turns_branch import load
from turns_dual_survivors import menu


def controls(a):
    f = a.folder
    root = a.repairs / "branch"
    spec = json.loads((f / (a.name + ".lock")).read_bytes())
    original, _ = load(root / "cross")
    proof = json.loads((f / "payments.json").read_bytes())
    require(
        proof["sha"] == spec["sha"] == digest(f / (a.name + ".json"))
        and spec["pool"] == digest(f / (a.name + ".pool")),
        "identity",
    )
    paid = proof["paid"]
    n = len(paid)
    A, B = menu(json.loads((f / (a.name + ".json")).read_bytes()))
    offer = sparse.hstack(
        [
            A,
            sparse.csr_matrix(
                (len(B), original.columns - original.sites), dtype=np.int64
            ),
        ],
        format="csr",
    )
    C = sparse.vstack([original.rows[paid], offer], format="csr")
    rhs = np.r_[original.rhs[paid], B]
    cost = (np.arange(original.columns) < original.sites).astype(np.int64) * UNIT
    scores = json.loads((root / "priced.info").read_bytes())["scores"]
    wanted = {r["route"]: r["augmented"] for r in scores}
    tree = json.loads((root / "priced.tree").read_bytes())
    cells = [p for p in leaves(tree, original.columns, 252) if p[0] in wanted]
    grades = json.loads((f / "leaf.json").read_bytes())
    count = 0
    for rule, items in proof["arm"].items():
        if rule == "union":
            allowed = spec["roster"]
        elif rule == "baseline":
            allowed = []
        else:
            arm, k = rule.rsplit(".", 1)
            allowed = spec["orders"][arm][: int(k)]
        for idx, (path, lo, hi, _, _) in enumerate(cells):
            gain = grades[rule]["gains"][idx]
            require((path in items) == (gain > 0), "report")
            if not gain:
                continue
            i, w = np.asarray(items[path], np.int64).T
            require(
                i.min() >= 0
                and i.max() < len(rhs)
                and min(w) > 0
                and all(spec["roster"][j - n] in allowed for j in i[i >= n]),
                "budget",
            )
            require(
                value(C, rhs, i, w, original.base * UNIT, cost, lo, hi)
                == gain + wanted[path],
                "payment value",
            )
            count += 1
    data = panels(a.repairs, f)
    P, Q = menu(json.loads((f / (a.name + ".pool")).read_bytes()))
    hits = {label: P @ x.T < Q[:, None] - 1e-6 for label, x in data.items()}
    out = {}
    for k in (8, 32):
        names = list(data)
        values = []
        for seed in range(100):
            selection = np.random.default_rng(952711 + seed).choice(
                len(Q), k, replace=False
            )
            values.append([int(hits[m][selection].any(0).sum()) for m in names])
        out[k] = {
            name: np.percentile(seq, [10, 50, 90]).tolist()
            for name, seq in zip(names, np.array(values).T, strict=True)
        }
    print("audited", count, "controls", out, flush=True)
    save(
        f / "checked.json",
        {"payments": count, "sha": digest(f / "payments.json"), "uniform": out},
    )


if __name__ == "__main__":
    controls(cli().parse_args())
