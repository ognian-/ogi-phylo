"""Fit once on observed training forks, then evaluate held sampled choices."""

import argparse
import csv
from collections import Counter, defaultdict
from pathlib import Path

import numpy as np
import retention_sheaf as sheaf
from retention_grade import check, examples, tabulate
from retention_trials import digest, read, save


def fit(rows, plan):
    f = np.array([[r[f"f{i}"] for i in range(28)] for r in rows])
    y = np.array([[r[f"s{i}"] for i in range(1, 5)] for r in rows])
    groups = [r["case"] for r in rows]
    weights = [1 / r["samples"] for r in rows]
    fitted = {}
    for name in plan["controls"]:
        x = f.copy()
        control = name
        if name in ("survival", "motion"):
            x[:, 12:] = 0
            keep = [12, 13] if name == "survival" else [24, 25]
            x[:, keep] = f[:, keep]
            control = "rank"
        fitted[name] = sheaf.fit(
            x,
            y,
            groups,
            weights=weights,
            control=control,
            rank=plan["rank"],
            ridge=plan["ridge"],
            seed=plan["seed"],
        )
    return fitted


def choices(folder, rows, locked):
    """Use only actually intervened actions, plus skip. Preserve native tiebreaks."""
    forks = defaultdict(list)
    for r in rows:
        forks[r["case"], r["slot"]].append(r)
    for (case, slot), opts in forks.items():
        p = read(folder / "runs" / case / opts[0]["parent"] / f"retain-{slot:06}.json")
        by_id = {r["mark"]: r for r in opts}
        features = {r["mark"]: r["features"] for r in p["rights"] if r["mark"] in by_id}
        for name, token in locked["tokens"].items():
            order = [m for m in sheaf.ordered_marks(p, token=token) if m in by_id]
            check(len(order) == len(opts) == opts[0]["samples"], (case, slot))
            scores = sheaf.quantized_scores(token, [features[m] for m in order])
            selected = by_id[order[0]] if scores[0] > 0 else {}
            yield {
                "case": case,
                "slot": slot,
                "n": len(opts),
                "control": name,
                "top": order[0],
                "score": scores[0],
                "selected": selected.get("mark"),
                "split": int(len(set(scores)) > 1),
                "spread": max(r["s4"] for r in opts) - min(r["s4"] for r in opts),
                "oracle": max(0, max(r["s4"] for r in opts)),
                **{
                    k: selected.get(k, 0)
                    for k in ("s1", "s2", "s3", "s4", "checked", "gap")
                },
            }


def observations(path):
    with path.open() as stream:
        return {r["observations"] for r in csv.DictReader(stream, delimiter="\t")}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path)
    parser.add_argument("split", choices=("train", "held"))
    parser.add_argument(
        "--prior", type=Path, required=True, help="Prior longitudinal archive"
    )
    args = parser.parse_args()
    folder = args.folder
    plan = read(folder / "PLAN.json")
    pins = {
        name: digest(Path(__file__).with_name(name))
        for name in (
            "route_temporal_fit.py",
            "retention_grade.py",
            "retention_trials.py",
            "retention_sheaf.py",
            "temporal_operator.py",
        )
    }
    pins["plan"] = digest(folder / "PLAN.json")
    if args.split == "held":
        locked = read(folder / "frozen.json")
        check(all(locked[k] == h for k, h in pins.items()), pins)
        check(locked["training"] == digest(folder / "train.tsv"), folder)
    rows, runs = examples(folder, plan[args.split])
    check(
        all(r[f"s{i + 1}"] == 0 for r in rows for i in range(r["slot"])),
        "unmatched prefix",
    )
    seen = {r["observations"] for r in runs}
    check(len(seen) == len(plan[args.split]), "duplicate observation basis")
    if args.split == "held":
        previous = (
            observations(args.prior / "train_runs.tsv")
            | observations(args.prior / "policy.tsv")
            | observations(folder / "train_runs.tsv")
        )
        check(seen.isdisjoint(previous), "overlapping observations")
        print("disjoint", len(seen), len(previous))
    elif (folder / "frozen.json").exists():
        raise ValueError("use a new folder for a new fit")
    tabulate(folder / f"{args.split}.tsv", rows)
    tabulate(folder / f"{args.split}_runs.tsv", runs)
    if args.split == "train":
        trained = fit(rows, plan)
        locked = {
            **pins,
            "models": {k: m.to_dict() for k, m in trained.items()},
            "tokens": {k: sheaf.export_model(m) for k, m in trained.items()},
            "training": digest(folder / "train.tsv"),
        }
        save(folder / "frozen.json", locked)
    tabulate(folder / f"{args.split}_choices.tsv", list(choices(folder, rows, locked)))
    print("founders/runs/draws", len(seen), len(runs), len(rows))
    print("slot,differentiated", Counter((r["slot"], bool(r["pairs"])) for r in rows))
    print("outcomes", Counter((r["slot"], r["s4"]) for r in rows))
    print(
        "receipts",
        sum(r["proofs"] for r in runs),
        "wall seconds",
        sum(r["wall_ns"] for r in runs) / 1e9,
    )


if __name__ == "__main__":
    main()
