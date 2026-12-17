"""Price new pair and triple menus with an operand-disjoint historical spectral training set."""

import argparse
import json
import time
from pathlib import Path

import numpy as np
from alternatives_dual import save
from construct_records_bank import decode
from cursors_dual_search import expand
from foundry_face import digest, require
from scipy import sparse
from turns_branch import load, payload
from turns_dual_grade import grade
from turns_dual_rank import metric, nominate


def independent(folder, parent, held):
    """Reuse the Search menu, excluding all exact operands encountered in the new menu."""
    label = "search"
    prep = np.load(folder / (label + "-base.npz"))
    info = json.loads((folder / (label + "-base.json")).read_text())
    raw = parent / "growth/search.extra"
    require(digest(raw) == info["sha"], "training source")
    offers = json.loads(raw.read_text())[-len(prep["gap"]) :]
    ids = [
        j
        for j in np.flatnonzero(prep["gap"] > 1e-6)
        if all(tuple(t) not in held for t in offers[j][-2:])
    ]
    # The first eligible rows in source order reduce matrix size. Training uses no payment labels.
    ids = np.random.default_rng(2328).choice(
        ids, size=min(6000, len(ids)), replace=False
    )
    require(len(ids) > 1000, "training length")
    off = np.cumsum([0] + [sum(len(u) for u in offers[i][-2:]) for i in ids])
    cols = np.array([v for i in ids for s in offers[i][-2:] for v in s])
    A = sparse.csr_matrix(
        (np.ones(len(cols), dtype=np.int64), cols, off), shape=(len(ids), 667)
    )
    A.sum_duplicates()
    return A, prep["gap"][ids]


def run(a, tag, prefix, first):
    t = time.process_time()
    root = a.folder.parent / "branch"
    prior = np.load(root / (first + ".npz"))
    n = len(prior["B"])
    if prefix == "near":
        b, _ = load(root / first)
        files = json.loads((a.folder.parent / "growth/union.extra").read_bytes())
        b = expand(b, payload(files))
        d = None
    else:
        b, d = load(root / prefix)
        files = json.loads((root / (prefix + ".extra")).read_bytes())[
            -(len(b.rhs) - n) :
        ]
    held = set()
    for rec in files:
        operands = rec[0] if len(rec) == 3 else rec[-2:]
        held.update(tuple(v) for v in operands)
    ref, demand = independent(a.folder, a.parent, held)
    require(
        np.array_equal(prior["B"], b.rhs[:n])
        and np.max(b.rhs[:n] - b.rows[:n] @ prior["x"]) <= 1e-6,
        "baseline",
    )
    X = b.rows[n:]
    g = b.rhs[n:] - X @ prior["x"]
    ids = np.flatnonzero(g > 1e-6)
    train = np.arange(len(g), len(g) + len(demand))
    y = prior["y"]
    paid = prior["active"][y > 1e-9]
    H = metric(
        prior["x"][:667], b.rows[paid, :667].toarray().astype(float), y[y > 1e-9]
    )
    limits = [k for k in a.limits if k <= len(ids)]
    require(limits, "insufficient proposals")
    choices = nominate(
        sparse.vstack((X[:, :667], ref), format="csr"),
        np.r_[g, demand],
        train,
        ids,
        H,
        max(limits),
        6613,
    )
    path = a.folder / (tag + "-base.npz")
    np.savez(
        path,
        n=n,
        x=prior["x"],
        y=y,
        active=prior["active"],
        gap=g,
        folds=np.zeros(len(g), int),
    )
    info = {
        "label": tag,
        "panels": [
            {"fold": 0, "train": len(train), "test": len(ids), "choices": choices}
        ],
        "slots": limits,
        "n": n,
        "v": float(prior["x"][:667].sum() + 375),
        "source": digest(path),
        "cpu": time.process_time() - t,
        "operands": len(held),
    }
    save(a.folder / (tag + "-freeze.json"), info)
    print(tag, len(ids), len(held), len(train), info["v"], info["cpu"], flush=True)
    # Loading the 41 original replacement checks and the complete-menu LP payments is deferred to grading.
    points = decode((root / "known.points").read_bytes(), b"POINTS2")
    contemporary = decode((root / "broad.points").read_bytes(), b"POINTS2")
    require(
        np.all(b.objective(points) == 627) and np.all(b.objective(contemporary) == 627),
        "replacement cost",
    )
    deficits = b.rhs[n:, None] - X @ points.T
    second = b.rhs[n:, None] - X @ contemporary.T
    weights = np.zeros(len(b.rhs))
    if d is not None:
        weights[d["active"]] = d["y"]
    w = weights[n:]
    checks = []
    for arm, order in choices.items():
        for k in limits:
            pick = order[:k]
            checks.append(
                {
                    "policy": arm,
                    "k": k,
                    "hits": int((deficits[pick].max(axis=0) > 0).sum()),
                    "broad": int((second[pick].max(axis=0) > 0).sum()),
                    "priced": int((w[pick] > 1e-9).sum()),
                    "mass": float(w[pick].sum()),
                    "top_load": float(w[pick] @ g[pick]),
                }
            )
    save(
        a.folder / (tag + "-checks.json"),
        {
            "witnesses": len(points),
            "paid": int((w > 1e-9).sum()),
            "payable": int((w[ids] > 1e-9).sum()),
            "full": None if d is None else float(d["x"][:667].sum() + 375),
            "rows": checks,
        },
    )
    if not a.only_freeze:
        grade(
            a.folder,
            tag,
            b,
            np.load(path),
            (
                "direct",
                "harmonic",
                "pressure",
                "spectral",
                "local",
                "shuffle",
                "joint",
                "sphere",
            ),
        )


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("parent", type=Path)
    p.add_argument("folder", type=Path)
    p.add_argument("--limits", nargs="+", type=int, default=[8, 32, 128])
    p.add_argument("--only-freeze", action="store_true")
    p.add_argument("--labels", nargs="+", default=["pair", "triple", "near"])
    a = p.parse_args()
    for trio in [
        ("fresh-pair", "tight", "base"),
        ("fresh-near", "near", "union"),
        ("fresh-triple", "triad", "union"),
    ]:
        if trio[0].removeprefix("fresh-") in a.labels:
            run(a, *trio)
