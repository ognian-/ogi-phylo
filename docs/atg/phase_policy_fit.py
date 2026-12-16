"""Estimate proof availability and its conditional amount before seeing the donor."""

import json

import numpy as np

from frontier_actions import require
from frontier_trials import data
from next_policy import ALL, CASES
from survive_predict import read_rows

ARCHIVE = "atg-native-adapt.VO62Qkr5"
SEED = 7719312
LEDGER = "schedule/producer/actions/held.tsv"


def design(root, seed, prefix, paths):
    # All features precede the purchase. Use only the first three predicted
    # checkpoints. The actual held arrival never enters this calculation.
    cases = (root / "fresh/physical/test.jsonl").read_bytes().splitlines()
    design = []
    for case, record, item, path in zip(CASES, cases, prefix, paths, strict=True):
        x = data(f"literal-{seed}/{case}")
        sites = len(x["reference"])
        patterns = {
            tuple(a != b for a in col)
            for b, col in zip(
                x["reference"], zip(*x["leaves"].values(), strict=True), strict=True
            )
        }
        require(all(any(c) for c in patterns), "nonvariable columns")
        offers = {c["id"]: c for c in json.loads(record)["candidates"]}
        rows = []
        for j, a in enumerate(ALL):
            f = offers[a]["features"]
            arrival, middle, pure = path[:, j, :3].T.astype(float)
            opened = [r["slots"][j].bit_count() for r in item["rows"]]
            rows.append(
                np.column_stack(
                    [
                        np.full(len(path), sites),
                        np.full(len(path), len(patterns)),
                        *[
                            np.full(len(path), f[k])
                            for k in (
                                "donor_count",
                                "support_size",
                                "top_aliases",
                                "new_support",
                                "new_aliases",
                                "root_matches",
                                "assignment_excess",
                            )
                        ],
                        opened,
                        arrival,
                        pure,
                        arrival - pure,
                        middle - pure,
                        (middle == pure).astype(float),
                        np.broadcast_to(np.eye(len(ALL))[j], (len(path), len(ALL))),
                    ]
                )
            )
        design.append(np.stack(rows, axis=1))
    return np.stack(design)


def historical_inputs(archive):
    for sub in ("", "confirm"):
        for rel in (
            LEDGER,
            "policy/observations.tsv",
            "policy/prefix.json",
            "paid/quartet/prices.npz",
            "fresh/physical/test.jsonl",
        ):
            yield archive / sub / rel


def history(archive):
    design_rows, floors = [], []
    for sub, seed in (("", 7719310), ("confirm", 7719311)):
        root = archive / sub
        table = read_rows(root / LEDGER)
        observed = read_rows(root / "policy/observations.tsv")
        donors = {r["case"]: int(r["donor"]) for r in observed}
        require(
            all(donors[r["case"]] == int(r["donor"]) for r in observed),
            "misaligned donors",
        )
        with np.load(root / "paid/quartet/prices.npz") as p:
            path = p["quartet_path"]
        prefix = json.loads((root / "policy/prefix.json").read_bytes())["rows"]
        x = design(root, seed, prefix, path)
        indexed = {(r["case"], r["candidate_id"]): int(r["floor"] or 0) for r in table}
        for i, case in enumerate(CASES):
            y = [indexed[case, a] for a in ALL]
            require(len(set(y) - {0}) <= 1, "heterogeneous positive lowers")
            design_rows.append(x[i, donors[case]])
            floors.append(y)
    return np.stack(design_rows), np.array(floors)


def fit(x, y, fresh, logistic):
    center = x.mean(axis=0)
    scale = np.maximum(1e-8, x.std(axis=0))

    def encode(val):
        return np.concatenate(
            [np.ones((*val.shape[:-1], 1)), (val - center) / scale], axis=-1
        )

    basis = encode(x)
    ridge = np.diag([0, *([4] * x.shape[-1])])
    if not logistic:
        return encode(fresh) @ np.linalg.solve(basis.T @ basis + ridge, basis.T @ y)

    beta = np.zeros(basis.shape[1])

    def sigmoid(z):
        return 1 / (1 + np.exp(-np.clip(z, -32, 32)))

    for _ in range(25):
        prob = sigmoid(basis @ beta)
        h = basis.T @ ((prob * (1 - prob))[:, None] * basis) + ridge
        diff = np.linalg.solve(h, basis.T @ (prob - y) + ridge @ beta)
        beta -= diff
        if np.max(np.abs(diff)) < 1e-9:
            break
    return sigmoid(encode(fresh) @ beta)


def predict(x, y, fresh):
    labels = y > 0
    probability = fit(x.reshape(-1, x.shape[-1]), labels.ravel(), fresh, True)
    # Every positive observation on a historical menu had the same floor.
    # Fit one conditional amount per founder and multiply by the probability
    # of earning it. Absence receives zero credit above the singleton floor.
    ok = labels.any(axis=1)
    target = y.max(axis=1) - x[:, 0, 0]
    excess = fit(x[ok, 0, :2], target[ok], fresh[:, 0, 0, :2], False)
    rates = np.broadcast_to(labels.mean(axis=0), probability.shape)
    return probability, probability * np.maximum(0, excess)[:, None, None], rates
