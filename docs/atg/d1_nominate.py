"""Seal contact rankings from partial score traces only. No full-size scores or target IDs."""

import argparse
import json
from heapq import heappush, heappushpop
from itertools import combinations
from pathlib import Path

import numpy as np
from d1_contacts import digest, dump, sample

BUDGETS = (4, 8, 16, 32, 64)
QUOTAS = (16, 128, 1024)


def rankings(rows, catalog):
    contacts = sorted(set().union(*(row["contacts"] for row in rows)))
    location = {c: j for j, c in enumerate(contacts)}
    f = np.zeros((len(contacts), len(rows)))
    for i, row in enumerate(rows):
        for c in row["contacts"]:
            f[location[c], i] = 1
    # The columns are individual coherent pilot traces. A contact can be
    # absent in every pilot and still be a legal, valuable choice.
    pair = list(combinations(range(len(f)), 2))
    i, j = np.array(pair).T
    h = f[i] * f[j]
    m = h @ f.T
    assert np.array_equal(h.T @ h, ((f.T @ f) ** 2 - (f * f).T @ (f * f)) / 2)
    gram = f @ (h.T @ h) @ f.T
    assert np.array_equal(gram, m.T @ m)
    values, vectors = np.linalg.eigh(gram)
    keep = (values > 1e-8) & (values >= values[-2] - 1e-8)
    basis = vectors[:, keep]
    projected = (m @ basis) @ basis.T
    scores = {
        "frequency": f.sum(axis=1),
        "pair_degree": (f @ f.T).sum(axis=1) - f.sum(axis=1),
        "third_degree": m.sum(axis=0),
        "rank_two": (projected**2).sum(axis=0),
    }
    universe = range(len(catalog))
    alias = {row[0]: len(row[6]) * len(row[7]) for row in catalog}
    tie = {i: sample("order", i) for i in universe}
    menus = {
        "random": sorted(universe, key=tie.get)[: max(BUDGETS)],
        "aliases": sorted(universe, key=lambda c: (-alias[c], tie[c]))[: max(BUDGETS)],
    }
    for name, val in scores.items():
        score = dict(zip(contacts, val.round(8), strict=True))
        menus[name] = sorted(universe, key=lambda c: (-score.get(c, 0), tie[c]))[
            : max(BUDGETS)
        ]

    # Each entry is one distinct triple. Retain the identity of both
    # pair axes when reconstructing a truncated proposal.
    index = {p: t for t, p in enumerate(pair)}
    nominees = {
        "observed": [],
        "rank_two": [],
        "pair_sum": [],
        "frequency": [],
        "random": [],
    }
    overlap = f @ f.T
    hits = f.sum(axis=1)
    for a, b, c in combinations(range(len(f)), 3):
        triple = tuple(contacts[t] for t in (a, b, c))
        order = sample("triple", triple)
        scores = (
            m[index[a, b], c],
            (
                projected[index[a, b], c]
                + projected[index[a, c], b]
                + projected[index[b, c], a]
            )
            / 3,
            overlap[a, b] + overlap[a, c] + overlap[b, c],
            hits[a] + hits[b] + hits[c],
            0,
        )
        for out, value in zip(nominees.values(), scores, strict=True):
            entry = (round(float(value), 8), -order, triple)
            if len(out) < max(QUOTAS):
                heappush(out, entry)
            else:
                heappushpop(out, entry)
    return {
        "seen_contacts": contacts,
        "budgets": BUDGETS,
        "quotas": QUOTAS,
        "rank": int(keep.sum()),
        "orders": menus,
        "triples": {
            n: [r[2] for r in sorted(t, reverse=True)] for n, t in nominees.items()
        },
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("owner", type=Path)
    folder = parser.parse_args().owner
    path = folder / "sealed.json"
    pilots = json.loads(path.read_text())
    catalog = folder / "catalog.json"
    assert digest(catalog) == pilots["catalog_sha256"]
    result = rankings(pilots["proposals"], json.loads(catalog.read_text()))
    dump(folder / "nominations.json", {"pilots_sha256": digest(path), **result})
    print(
        "sealed",
        len(result["seen_contacts"]),
        "pilot contacts",
        digest(folder / "nominations.json"),
    )


if __name__ == "__main__":
    main()
