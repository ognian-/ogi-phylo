"""Repeat the exploratory query-budget comparison on earlier menus.

No new native solves. Reuse the old weighted tables and reconstruct terminal
trajectories with the packed implementation. The archives have been studied
previously and provide a sensitivity check only.
"""

import argparse
import json
from itertools import groupby
from pathlib import Path

import numpy as np

import diverge_grade as dg
import frontier_trials as ft
import geo_panel as ep
import response_intervene as model
import response_intervene_bits as packed
import response_intervene_probe as qp
import survive_predict as sp
from directed_geometry import check

RULES = ("frequency", "spread", "energy", "rank1", "joint_energy", "joint_ridge")
LIMITS = (0, 2, 4, 6, 8, 100)


def archived(root):
    folder = root.parent / model.PREVIOUS / "labels"
    ep.require_pins(
        folder, json.loads((folder / "scenarios.json").read_bytes())["files"]
    )
    cases = {
        r["uid"]: r for r in sp.read_rows(root / "intervene/cases.tsv")[: model.HISTORY]
    }
    for part in ("train", "test"):
        data = sp.read_rows(folder / f"{part}_cases.tsv")
        outcomes = {
            (r["uid"], r["candidate_id"]): int(r["literal"])
            for r in sp.read_rows(folder / f"{part}.tsv")
        }
        for uid, group in groupby(data, lambda r: r["uid"]):
            trial = list(group)
            check(
                [int(t["scenario"]) for t in trial] == list(range(50)), "scenario count"
            )
            x = ft.data("literal-" + uid)
            check(
                ep.sha(ep.encode(x["leaves"])) == cases[uid]["obs"], "wrong word basis"
            )
            weights = qp.integer_masses([float(r["probability"]) for r in trial])
            codes = np.array([[int(row[k]) for k in sp.ALL] for row in trial])
            y = np.array([outcomes[uid, k] for k in sp.ALL])
            yield uid, x, codes, weights, y


def case(key, x, codes, weights, y):
    words = np.unique(codes)
    cells = (codes[:, :, None] == words[None, None, :]).astype(np.int64)
    mass = np.einsum("s,sak->ak", weights, cells)
    lower, upper = qp.intervals(x, words)
    paths = packed.predict(x, words)
    check(
        np.array_equal(upper, paths[:, 0]) and (lower <= paths[:, -1]).all(),
        "inconsistent intervals",
    )
    expected = mass @ paths[:, -1]
    full = sp.H if expected[-1] == expected.min() else int(expected.argmin())
    for rule in RULES:
        history = qp.probe(
            rule, mass, weights, cells, lower, upper, paths[:, -1].__getitem__
        )
        check(history[-1][0] == full, "wrong terminal action")
        for budget in LIMITS:
            n = min(len(history) - 1, budget)
            action, live, _ = history[n]
            yield {
                "uid": key,
                "budget": budget,
                "rule": rule,
                "choice": sp.ALL[action],
                "words": len(words),
                "queries": n,
                "proved": int(live == 1),
                "same": int(action == full),
                "excess": (expected[action] - expected.min()) / weights.sum(),
                "terminal": int(y[action]),
                "regret": int(y[action] - y.min()),
            }


def run(q, verify):
    raw = []
    for args in archived(q):
        raw.extend(case(*args))
    groups = {
        (b, r): [row for row in raw if row["budget"] == b and row["rule"] == r]
        for b in LIMITS
        for r in RULES
    }
    summary = []
    paired = []
    draws = np.random.default_rng(128431).integers(
        model.HISTORY, size=(4000, model.HISTORY)
    )
    weights = np.stack([np.bincount(d, minlength=model.HISTORY) for d in draws])
    for (b, r), rows in groups.items():
        check(len({row["uid"] for row in rows}) == len(rows) == model.HISTORY, "roster")
        summary.append(
            {
                "budget": b,
                "rule": r,
                **{
                    k: sum(row[k] for row in rows)
                    for k in (
                        "words",
                        "queries",
                        "proved",
                        "same",
                        "excess",
                        "terminal",
                        "regret",
                    )
                },
            }
        )
        for ref in ("spread", "energy", "joint_energy"):
            if r == ref:
                continue
            for key in ("queries", "excess", "terminal"):
                baseline = groups[b, ref]
                diff = np.array(
                    [a[key] - v[key] for a, v in zip(baseline, rows, strict=True)]
                )
                paired.append(
                    {
                        "budget": b,
                        "rule": r,
                        "control": ref,
                        "endpoint": key,
                        **dg.comparison(diff, weights),
                    }
                )
    files = {
        k + ".tsv": ep.tsv(v)
        for k, v in (("predictions", raw), ("summary", summary), ("paired", paired))
    }
    files["manifest.json"] = ep.encode(
        {
            "source": ep.pins(
                ep.SOURCE,
                [
                    "response_intervene_archive.py",
                    "response_intervene_bits.py",
                    "response_intervene_probe.py",
                ],
            ),
            "inputs": ep.pins(
                q.parent / model.PREVIOUS / "labels",
                ["scenarios.json", "train.tsv", "test.tsv"],
            ),
            "records": ep.pins(q / "intervene", ["cases.tsv"]),
            "files": {k: ep.sha(v) for k, v in files.items()},
        }
    )
    ep.publish(q / "intervene/earlier", files, verify)
    print(files["summary.tsv"].decode())


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("q", type=Path)
    cli.add_argument("--verify", action="store_true")
    args = cli.parse_args()
    run(args.q.resolve(), args.verify)
