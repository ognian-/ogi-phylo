"""Ablate conditional displacement pricing on the same frozen menus."""

import argparse
import json
import time
from pathlib import Path

import numpy as np
from alternatives_dual import save
from foundry_face import digest, require
from turns_branch import load
from turns_dual_grade import grade
from turns_dual_rank import metric, pressure

ABLATIONS = ("diagonal", "no_global", "budget", "scale", "modes32")


def precision_models(x, paid, weights):
    """Return displacement covariances. Precision is their inverse."""
    scale = 0.001 + np.clip(x, 0, 1)
    D = np.diag(1 / scale)
    P = (paid.T * (25 * weights)) @ paid
    system = D + P + 10
    require(
        np.max(np.abs(metric(x, paid, weights) @ system - np.eye(len(x)))) < 1e-6,
        "metric decomposition",
    )
    # Preserve the diagonal and budget exactly. Use a truncated paid-site spectrum in the standardized coordinates.
    root = np.sqrt(scale)
    values, U = np.linalg.eigh((P * root) * root[:, None])
    Q = U[:, -32:] / root[:, None]
    low = (Q * values[-32:]) @ Q.T
    return {
        "diagonal": np.diag(1 / np.diag(system)),
        "no_global": np.linalg.inv(D + P),
        "budget": np.linalg.inv(D + 10),
        "scale": np.diag(scale),
        "modes32": np.linalg.inv(D + 10 + low),
    }


def run(a, tag, prefix):
    t = time.process_time()
    f = a.folder
    base = np.load(f / (tag + "-base.npz"))
    original = json.loads((f / (tag + "-freeze.json")).read_text())
    require(original["source"] == digest(f / (tag + "-base.npz")), "freeze")
    b, _ = load(prefix)
    n = original["n"]
    y = base["y"]
    paid = base["active"][y > 1e-9]
    models = precision_models(
        base["x"][:667], b.rows[paid, :667].toarray().astype(float), y[y > 1e-9]
    )
    panels = []
    gap = base["gap"]
    for panel in original["panels"]:
        fold = panel["fold"]
        keep = np.flatnonzero((base["folds"] == fold) & (gap > 1e-6))
        ids = keep[np.argsort(-gap[keep], kind="stable")]
        require(
            len(ids) == panel["test"]
            and ids[: len(panel["choices"]["direct"])].tolist()
            == panel["choices"]["direct"],
            "ordering mismatch",
        )
        Z = b.rows[n + ids, :667].toarray().astype(float)
        selections = {}
        for label in a.models:
            selections[label] = ids[
                pressure(Z, gap[ids], models[label], max(original["slots"]))
            ].tolist()
        panels.append({"fold": fold, "test": len(ids), "choices": selections})
    info = {**original, "panels": panels, "cpu": time.process_time() - t}
    title = tag + "-" + a.tag
    save(f / (title + "-freeze.json"), info)
    # Store only a pointer to the original bytes. All supports and quota labels are frozen before the ablation.
    ref = f / (title + "-base.npz")
    if not ref.exists():
        ref.symlink_to(tag + "-base.npz")
    grade(f, title, b, base, a.models)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("parent", type=Path)
    p.add_argument("folder", type=Path)
    p.add_argument("--tag", default="ablate")
    p.add_argument(
        "--models", type=str, nargs="+", choices=ABLATIONS, default=list(ABLATIONS)
    )
    p.add_argument("--labels", nargs="+", default=["search", "deeper"])
    a = p.parse_args()
    roots = {
        "search": a.parent / "growth/search",
        "deeper": a.parent / "growth/deeper",
        "fresh-pair": a.folder.parent / "branch/tight",
        "fresh-triple": a.folder.parent / "branch/triad",
    }
    for label in a.labels:
        run(a, label, roots[label])
