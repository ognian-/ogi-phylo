"""Issue forced terminal equalities directly from the paid d10 receipt."""

import json
from argparse import ArgumentParser
from pathlib import Path

import numpy as np
from repairs_signal import digest, require
from reversals_dual_verify import extract
from reversals_growth import observations
from reversals_growth_paths import prepare, probe

BEFORE = "atg-reversals.kWiz1OWq"
IDS = [1, 12, 13, 18, 24, 34, 39, 41, 48, 49, 52, 53, 54, 57]


def sources(root):
    old = root.parent / BEFORE
    src = old / "branch/issued"
    inp = old / "branch/live.points"
    history = json.loads((old / "branch/expand.json").read_text())
    require(
        history["E4"] == IDS
        and digest(inp)
        == "d0767a78ca6cf3bca32ab566c3a197a40d24416b37fd478c721c5f8cdcdafb1a",
        "panel binding",
    )
    x = np.loadtxt(inp, dtype=int, skiprows=1)[:, :667]
    raw = np.ascontiguousarray(observations(src / "source.pb"), np.uint8)
    base = np.array([len(np.unique(t)) - 1 for t in raw])
    keys = {(int(s),): int(base[s]) for s in np.flatnonzero(base)}
    keys.update({s: v + int(base[list(s)].sum()) for s, v in extract([src]).items()})
    return raw, base, x + base, keys


def issue(root, check=False, extra=()):
    old = root.parent / BEFORE
    raw, base, prices, keys = sources(root)
    menus = prices[IDS]
    ids = IDS
    if extra:
        ids = []
        rows = []
        for panel in extra:
            path = root / "branch" / panel
            q = np.atleast_2d(np.loadtxt(path, dtype=int, skiprows=1))[:, :667] + base
            if panel == "search.points":
                q = q[:4]
            rows.append(q)
            ids.extend(f"{path.stem}-{i}" for i in range(len(q)))
            print(panel, digest(path), flush=True)
        menus = np.vstack(rows)
    M, W = prepare(keys, raw)
    ds, _garbage = probe(old / "growth/paths.so", M, W, menus, [[0, 1]], raw, True)
    require(np.all(menus.sum(1) == 628), "price")
    for pos, i in enumerate(ids):
        p = ds[pos]
        cap = menus[pos]
        groups = np.array([len(np.unique(r)) for r in p])
        if (groups < cap + 1).any():
            print(
                i,
                "regions_impossible",
                np.flatnonzero(groups < cap + 1) + 1,
                flush=True,
            )
        # When every state region is named, equal nucleotides in
        # different forced blocks must be separated.
        labels = np.where((groups == cap + 1)[:, None], p, raw)
        data = np.column_stack([cap, p, labels, raw])
        path = root / "signal" / f"{i}.in"
        if path.exists() or check:
            require(np.array_equal(np.loadtxt(path, dtype=int), data), "input drift")
        else:
            np.savetxt(path, data, fmt="%d")
        print(i, (groups == cap + 1).sum(), digest(path), flush=True)


if __name__ == "__main__":
    cli = ArgumentParser()
    cli.add_argument("root", type=Path)
    cli.add_argument("--check", action="store_true")
    cli.add_argument("--extra", nargs="*")
    a = cli.parse_args()
    issue(a.root.resolve(), a.check, a.extra)
