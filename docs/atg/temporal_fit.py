"""Fit policies on complete paired training runs only and freeze native tokens."""

import argparse
import csv
import json
from pathlib import Path

import numpy as np
from temporal_operator import export_model, fit, fit_ridge
from temporal_trials import cohort, digest

FEATURES = [f"f{j}" for j in range(28)]
STAGES = ["s1", "s2", "s3", "s4"]


def read(folder, stage, arms):
    groups = {
        c: {}
        for c, _, kind in cohort()
        if kind.startswith("fresh") == (stage != "train")
    }
    with (folder / f"{stage}.tsv").open() as f:
        for r in csv.DictReader(f, delimiter="\t"):
            c, a = r["case"], r["arm"]
            if a not in arms or a in groups[c]:
                raise ValueError(f"duplicate or unknown arm {a}")
            path = folder / a / c
            proof = json.loads((path / "replay.json").read_bytes())
            snap = json.loads((path / "root-000000.json").read_bytes())["temporal"]
            if (
                proof["observations_sha256"] != r["basis"]
                or proof["best_checked"]["literal_sha256"] != r["literal"]
                or proof["lower_bound"] != int(r["lower"])
                or proof["upper_bound"] != int(r["upper"])
                or int(r["s4"]) != proof["best_checked"]["TOTAL"]
                or int(r["total"]) != int(r["s4"])
                or snap["features"] != [int(r[k]) for k in FEATURES]
                or snap["chosen"] != bool(int(r["chosen"]))
            ):
                raise ValueError(f"inconsistent trajectory {path}")
            events = [
                json.loads(line)
                for line in (path / "LEDGER.jsonl").read_bytes().splitlines()
            ]
            parent = next(
                e
                for e in events
                if e["event"] == "commit" and e["snapshot"] == r["parent"]
            )
            r["source"] = parent["source_sha256"]
            r["witness"] = parent["witness_sha256"]
            if [int(r[s]) for s in STAGES] != [
                e["total"] for e in events if e["event"] == "search"
            ]:
                raise ValueError(f"changed stages {path}")
            groups[c][a] = r
    for case, rows in groups.items():
        labels = ["source", "basis", "witness", "initial"]
        if stage != "menus":
            labels.extend([*FEATURES, "evaluated"])
        if set(rows) != set(arms) or any(
            len({r[k] for r in rows.values()}) != 1 for k in labels
        ):
            raise ValueError(f"incomplete or inconsistent fork {case}")
    return groups


def arrays(rows):
    x = np.array([[int(g["base"][k]) for k in FEATURES] for g in rows.values()])
    y = np.array(
        [
            [int(g["base"][s]) - int(g["expand"][s]) for s in STAGES]
            for g in rows.values()
        ]
    )
    return x[:, :12], x[:, 12:], y


def train(folder):
    config = json.loads((folder / "PLAN.json").read_text())
    rows = read(folder, "train", ["base", "expand"])
    if any(
        int(r["later"]) or not int(r["evaluated"])
        for pair in rows.values()
        for r in pair.values()
    ):
        raise ValueError("training requires exactly one contested fork per founder")
    d, x, y = arrays(rows)
    groups = [g["base"]["basis"] for g in rows.values()]
    if len(set(groups)) != config["train"]:
        raise ValueError("duplicate training basis")
    config_rank = config["rank"]
    kwargs = {"ridge": config["ridge"]}
    current = x.copy()
    current[:, 6:] = 0
    models = {
        "static": fit(d, x, y, groups, rank=0, **kwargs),
        "ridge": fit_ridge(d, x, y, groups, **kwargs),
        "snapshot": fit(d, current, y, groups, rank=config_rank, **kwargs),
        "operator": fit(d, x, y, groups, rank=config_rank, **kwargs),
    }
    freeze = {
        "models": {k: m.to_dict() for k, m in models.items()},
        "train": digest(folder / "train.tsv"),
        "bases": groups,
        "plan": digest(folder / "PLAN.json"),
        "numpy": np.__version__,
        "operator": digest(Path(__file__).with_name("temporal_operator.py")),
    }
    with (folder / "models.json").open("x") as f:
        json.dump(freeze, f, indent=2, allow_nan=False)
    with (folder / "tokens.json").open("x") as f:
        json.dump({k: export_model(m) for k, m in models.items()}, f, indent=2)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path)
    train(parser.parse_args().folder)


if __name__ == "__main__":
    main()
