"""Descriptive seven-name selection ceilings on frozen G4 blocks. No native claim."""

import argparse
import csv
from itertools import combinations
from pathlib import Path

import diverge_quartet as study
import flow_shape_check as independent
import numpy as np
from flow_shape_check import DATA, require


def choose(profiles, reference, anchors):
    picked = list(anchors)
    diversity = (profiles != reference).sum(1)
    for t in anchors:
        diversity += (profiles != profiles[t]).sum(1)
    while len(picked) < 7:
        diversity[picked] = -1
        t = int(diversity.argmax())
        picked.append(t)
        diversity += (profiles != profiles[t]).sum(1)
    return picked


def measure(row):
    folder = DATA / "frozen" / row["case"]
    lines = (folder / "proof.txt").read_text().splitlines()
    require(study.sha(folder / "source.pb") == lines[1] == row["file_sha256"])
    g = independent.native(folder / "source.pb")
    obs = independent.parse_tree(g)[0]
    independent.check_identity(
        {"observations_sha256": lines[2], "reference_sha256": lines[3]},
        obs,
        g.reference,
        g.reference_id,
    )
    blocks = []
    for line in lines[6:]:
        count, *r = map(int, line.split())
        blocks.append(r[:count])
    sites = [s for b in blocks for s in b]
    index = {p: i for i, p in enumerate(sites)}
    require(len(sites) == len(index))
    ref = np.array(
        [b"ACGT".index(g.reference[p - 1 : p].upper()) for p in sites], dtype=np.uint8
    )
    profiles = np.tile(ref, (len(obs), 1))
    for t, name in enumerate(sorted(obs)):
        for p, m in obs[name]:
            if p in index:
                profiles[t, index[p]] = [1, 2, 4, 8].index(m)
    starts = np.cumsum([0, *map(len, blocks[:-1])])
    full = np.add.reduceat(
        [len(set(col) | {m}) - 1 for col, m in zip(profiles.T, ref, strict=True)],
        starts,
    )
    anchors = list(map(int, lines[4].split()[:3]))
    for mode, picked in (
        ("prefix", list(range(7))),
        ("anchored", choose(profiles, ref, anchors)),
        ("free", choose(profiles, ref, [])),
    ):
        columns = np.vstack((ref, profiles[picked])).T
        unique, ids = np.unique(columns, axis=0, return_inverse=True)
        a = unique.T
        costs = np.column_stack(
            [
                independent.sankoff(a[1:, j : j + 8], a[0, j : j + 8])
                for j in range(0, len(unique), 8)
            ]
        )
        values = np.add.reduceat(costs[:, ids.ravel()], starts, axis=1)
        excess = np.maximum(values - full, 0)
        singleton = int(row["singleton"])
        minimum = singleton + int(excess.sum(axis=1).min())
        # Descriptive follow-up. Pay every block on a single shared
        # face. Each cell independently minimizes over consistent trees.
        score = -1
        for q in combinations(range(7), 4):
            order, indices, _ = independent.axis(7, q)
            cells = singleton + np.minimum.reduceat(excess[order], indices, axis=0).sum(
                axis=1
            )
            if cells.min() > score:
                score = int(cells.min())
                face = ",".join(str(picked[t]) for t in q)
                costs_by_shape = ",".join(map(str, cells))
        require(score <= minimum)
        yield (
            {
                "case": row["case"],
                "mode": mode,
                "ranks": ",".join(map(str, picked)),
                "patterns": len(unique),
                "base": singleton + int(excess.min(axis=0).sum()),
                "projection": minimum,
                "g4": row["shape"],
                "archived": row["archived_lower"],
                "delta": minimum - int(row["shape"]),
            },
            {
                "case": row["case"],
                "mode": mode,
                "ranks": face,
                "quartet": score,
                "g4": row["shape"],
                "cells": costs_by_shape,
            },
        )


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path)
    parser.add_argument("--verify", action="store_true")
    args = parser.parse_args()
    with (DATA / "frozen.tsv").open() as f, (args.folder / "results.tsv").open() as g:
        frozen = csv.DictReader(f, delimiter="\t")
        verified = csv.DictReader(g, delimiter="\t")
        rows = []
        faces = []
        for r, v in zip(frozen, verified, strict=True):
            block, prices = zip(*measure(r), strict=True)
            require(
                r["case"] == v["case"]
                and block[0]["projection"] == int(v["projection"])
                and prices[0]["quartet"] <= int(v["quartet"])
            )
            print(r["case"], r["shape"], *(b["projection"] for b in block), flush=True)
            rows.extend(block)
            faces.extend(prices)
    require(len(rows) == 33)
    names = args.folder / "names.tsv"
    study.write(names, study.tsv(rows), args.verify or names.exists())
    study.write(args.folder / "faces.tsv", study.tsv(faces), args.verify)


if __name__ == "__main__":
    main()
