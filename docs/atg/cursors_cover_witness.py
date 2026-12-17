"""Supply an exact projected upper witness for wide row 449519."""

import argparse
import json
from pathlib import Path

import active_parity as ap
import numpy as np
import reach_records as rr
from alternatives_cover_reference import SITES, evaluate
from memory_parity_merge import require
from scipy.sparse.csgraph import connected_components, minimum_spanning_tree


def distance(u):
    return (u[:, None] != u).sum(axis=-1)


def upper(raw):
    observed = np.unique(raw[SITES].T, axis=0)
    # A median of one word from the large component and two singletons.
    # This construction is purely primal, so its provenance is immaterial.
    med = np.array([int(site in (38, 65, 410, 587)) for site in SITES], dtype=np.uint8)
    panel = np.vstack([observed, med])
    d = distance(panel)
    mst = minimum_spanning_tree(d).tocoo()
    require(len(mst.data) == len(panel) - 1, "missing spanning edge")
    added = {bytes(med)}
    for i, j in zip(mst.row, mst.col, strict=True):
        x = panel[i].copy()
        y = panel[j]
        for k in np.flatnonzero(x != y):
            x[k] = y[k]
            added.add(bytes(x))
    hidden = sorted(added - set(map(bytes, observed)))
    return np.array([list(x) for x in hidden], dtype=np.uint8)


def check(raw, hidden):
    terminals = raw[SITES].T
    all_words = np.unique(np.vstack([terminals, hidden]), axis=0)
    require(
        hidden.shape == (10, len(SITES)) and hidden.max() <= 3,
        "unexpected witness words",
    )
    require(len(all_words) == 104, "distinct witness size")
    groups, _ = connected_components(distance(all_words) == 1, directed=False)
    require(groups == 1, "witness disconnected")
    return len(all_words) - 1


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("results", type=Path)
    cli.add_argument("witness", type=Path)
    a = cli.parse_args()
    states = np.array(
        rr.columns(*rr.data(ap.inputs(a.results) / "source.pb")), dtype=np.uint8
    )
    lower = evaluate(states) + int(states[SITES].max(axis=1).sum())
    hidden = upper(states)
    a.witness.write_text(json.dumps(hidden.tolist()) + "\n")
    read = np.array(json.loads(a.witness.read_text()), dtype=np.uint8)
    score = check(states, read)
    require(score == lower == 103, "projected optimum")
    print(
        "observed",
        94,
        "extra",
        len(read),
        "minimum",
        score,
        "support width",
        len(SITES),
    )
