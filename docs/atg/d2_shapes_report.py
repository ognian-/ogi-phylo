"""Audit the sealed named-tree trial and report paired owner-level comparisons."""

import argparse
import csv
import json
import subprocess
from functools import cache
from pathlib import Path

import d2_shapes as trial
import numpy as np


def sankoff(trees, columns):
    # Independent min-plus calculation for all 527 named topologies.
    # A and C suffice since any other internal letter can be mapped to A
    # without changing terminal states or increasing a Hamming distance.
    bits = np.array(columns, dtype=np.uint16)

    @cache
    def stem(tree):
        if isinstance(tree, int):
            state = ((bits >> tree) & 1).astype(np.uint8)
            return np.stack((state, 1 - state))
        inside = stem(tree[0]) + stem(tree[1])
        return np.minimum(inside, 1 + inside[::-1])

    rows = np.stack([stem(t)[0] for t in trees])
    stem.cache_clear()
    return rows


def check_literal(path, columns, topology, price):
    graph = trial.native(path)
    observed, children, root, total, _ = trial.parse_tree(graph, literal=True)
    assert graph.reference == b"A" * len(columns) and total == price
    assert observed == trial.sparse_rows(graph.reference, trial.observations(columns))

    def decode(vertex):
        if not children[vertex]:
            return trial.NAMES.index(graph.names[vertex].decode("ascii"))
        left, right = children[vertex]
        return decode(left), decode(right)

    (child,) = children[root]
    assert sorted(trial.clades(decode(child))) == sorted(trial.clades(topology))


def audit(folder, cli, seed, row, result):
    key, cohort = row["key"], row["cohort"]
    groups = trial.covers(key)
    assert row["groups"] == list(map(list, groups))
    cuts = trial.latent(key, groups, cohort == "grouped")
    visible = trial.draw(cuts, trial.owner_random(key, "visible"), trial.S + trial.P)
    if cohort == "shift":
        cuts = trial.latent(key, groups, False, seed)
    hidden = trial.draw(cuts, trial.owner_random(key, "unseen", seed), trial.H, visible)
    assert row["columns"] == list(visible) and result["columns"] == list(hidden)
    trees = trial.language(groups)
    costs = sankoff(trees, visible + hidden)
    s = costs[:, : trial.S].sum(axis=1, dtype=int)
    p = costs[:, trial.S : len(visible)].sum(axis=1, dtype=int)
    h = costs[:, len(visible) :].sum(axis=1, dtype=int)
    assert np.array_equal(s + p + h, result["total"]) and np.array_equal(
        h, result["hidden"]
    )

    folder_p = folder / "proofs" / key
    g4 = row["g4"]
    response = json.loads(
        subprocess.check_output(
            [cli, "joint", "--verify-g4", folder_p, "100000000", "268435456", "30000"],
            timeout=30,
            text=True,
        )
    )
    assert trial.digest(folder_p / "proof.txt") == g4["receipt"]
    assert trial.digest(folder_p / "source.pb") == g4["proof_source"]
    lines = (folder_p / "proof.txt").read_text().splitlines()
    assert list(map(int, lines[4].split())) == g4["anchors"] + [g4["blocks"]]
    assert list(map(int, lines[5].split())) == (
        [g4["singleton"], g4["independent"]]
        + g4["cells"]
        + [g4["lower"], g4["preferred"]]
    )
    assert response["lower_bound"] == g4["lower"]
    check_literal(folder_p / "source.pb", visible[trial.S :], trees[0], p[0])
    shapes = np.array([trial.shape(t, g4["anchors"]) for t in trees])
    assert np.all(p >= np.array(g4["cells"])[shapes])
    proposals = trial.nominate(key, s, p, g4, shapes)
    assert all(v == row[k] for k, v in proposals.items())

    path = folder / "witnesses" / key / "winner.pb"
    assert trial.digest(path) == result["witness"]
    paid = row["lists"]["svd_shape"][:4]
    first = len(trial.ACTIONS) - len(trial.TRIPLES)
    winner = min([0, *(first + i for i in paid)], key=result["total"].__getitem__)
    assert result["aligned4_winner"] == winner
    check_literal(path, visible + hidden, trees[winner], result["total"][winner])


def measure(row, result):
    h = np.asarray(result["hidden"])
    t = np.asarray(result["total"])
    f = len(t) - len(trial.TRIPLES)
    proper = t[trial.SUBSETS].min(axis=1)
    essential = (t[f:] < t[0]) & (proper == t[0])
    assert int(essential.sum()) == result["essential"]
    g4 = row["g4"]
    owner = {
        "key": row["key"],
        "cohort": row["cohort"],
        "informative": int(row["informative"]),
        "variable_shape": sum(bool(x) for x in row["shapes"]) > 1,
        "delay": g4["lower"] - g4["independent"],
        "shape_range": max(g4["cells"]) - min(g4["cells"]),
        "production": g4["work"],
        "verification": g4["replay"],
        "positive": row["positive"],
        "base_total": t[0],
        "base_hidden": h[0],
        "essential": int(essential.sum()),
        "best_triple": max(0, t[0] - t[f:].min()),
        "best_any": t[0] - t.min(),
        "best_proper": t[0] - t[:f].min(),
        "best_hidden": max(0, h[0] - h[f:].min()),
        "pricing_ns": row["pricing_ns"],
        "nomination_ns": row["nomination_ns"],
        "grade_ns": result["pricing_ns"],
    }
    records = []
    for policy, slate in row["lists"].items():
        assert len(set(slate)) == len(slate) == max(trial.BUDGETS)
        for k in trial.BUDGETS:
            paid = np.asarray(slate[:k])
            ids = paid + f
            index = ids[np.argmin(t[ids])]
            best = index if t[index] < t[0] else 0
            records.append(
                {
                    "key": row["key"],
                    "cohort": row["cohort"],
                    "policy": policy,
                    "k": k,
                    "hidden": max(0, h[0] - h[ids].min()),
                    "total": t[0] - t[best],
                    "hidden_at_total": h[0] - h[best],
                    "best": best,
                    "beats_subsets": int(np.any(t[ids] < proper[paid])),
                    "essential": int(np.any(essential[paid])),
                    # Diagnostic only. A complete newly enabled menu
                    # would also give access to its proper subsets.
                    "enabled": t[0] - min(proper[paid].min(), t[best]),
                }
            )
    return owner, records


def write(path, rows):
    with path.open("x") as f:
        out = csv.DictWriter(
            f, fieldnames=list(rows[0]), delimiter="\t", lineterminator="\n"
        )
        out.writeheader()
        out.writerows(rows)


def analyze(owners, records):
    groups = np.array([o["cohort"] for o in owners])
    informative = np.array([bool(o["informative"]) for o in owners])
    policies = sorted({r["policy"] for r in records})
    rng = np.random.default_rng(20261215)
    for k in trial.BUDGETS:
        matrix = {
            name: [r for r in records if r["k"] == k and r["policy"] == name]
            for name in policies
        }
        for name, mask in (
            ("main", groups != "shift"),
            ("free", groups == "free"),
            ("grouped", groups == "grouped"),
            ("shift", groups == "shift"),
            ("active", (groups != "shift") & informative),
        ):
            n = int(mask.sum())
            if not n:
                continue
            # One independent unit is a generated owner. Preserve each
            # stratum's number of owners, and resample policies together.
            strata = [np.flatnonzero(groups[mask] == c) for c in trial.COHORTS]
            idx = np.concatenate(
                [rng.choice(a, size=(5000, len(a))) for a in strata if len(a)], axis=1
            )
            for outcome in ("hidden", "total", "hidden_at_total", "enabled"):
                amounts = {
                    p: np.array([r[outcome] for r in matrix[p]], dtype=float)[mask]
                    for p in policies
                }
                for p in ("svd", "direct"):
                    amounts[p + "_permuted"] = (
                        amounts[p + "_shift1"] + amounts[p + "_shift2"]
                    ) / 2
                for policy, data in amounts.items():
                    delta = amounts["svd_shape"] - data
                    low, high = np.percentile(delta[idx].mean(axis=1), [2.5, 97.5])
                    yield {
                        "group": name,
                        "n": n,
                        "k": k,
                        "outcome": outcome,
                        "policy": policy,
                        "mean": round(data.mean(), 6),
                        "aligned_minus": round(delta.mean(), 6),
                        "lower": round(low, 6),
                        "upper": round(high, 6),
                        "wins": int((delta > 0).sum()),
                        "ties": int((delta == 0).sum()),
                        "losses": int((delta < 0).sum()),
                    }


def run(folder, out, cli):
    assert __debug__
    stage = folder / "SEALED.json"
    seal = json.loads(stage.read_text())
    reveal = json.loads((folder / "reveal.json").read_text())
    assert reveal["seal"] == trial.digest(stage)
    assert seal["offers"] == trial.digest(folder / "offers.jsonl")
    assert seal["plan"] == trial.digest(folder / "plan.json")
    plan = json.loads((folder / "plan.json").read_text())
    assert all(
        trial.digest(trial.ROOT / s) == pin for s, pin in plan["sources"].items()
    )
    assert trial.digest(cli) == plan["verifier"]
    offers = (folder / "offers.jsonl").read_text().splitlines()
    grades = (folder / "grade.jsonl").read_text().splitlines()
    owners, records = [], []
    for (cohort, key), given, actual in zip(
        trial.families(), offers, grades, strict=True
    ):
        row, result = json.loads(given), json.loads(actual)
        assert row["key"] == result["key"] == key and row["cohort"] == cohort
        audit(folder, cli, reveal["seed"], row, result)
        owner, values = measure(row, result)
        owners.append(owner)
        records.extend(values)
    out.mkdir(parents=True, exist_ok=False)
    write(out / "owners.tsv", owners)
    write(out / "purchases.tsv", records)
    write(out / "comparisons.tsv", list(analyze(owners, records)))
    print(
        "checked",
        len(owners),
        "proofs and exported winners,",
        len(owners) * len(trial.ACTIONS),
        "named tree price vectors,",
        len(records),
        "budgeted owner-policy outcomes",
    )


if __name__ == "__main__":
    if not __debug__:
        raise RuntimeError("Run with assertions enabled")
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("folder", type=Path)
    p.add_argument("--out", type=Path)
    p.add_argument("--larch3", type=Path, default=trial.ART / "larch3-primary")
    args = p.parse_args()
    run(args.folder, args.out or args.folder / "analysis", args.larch3)
