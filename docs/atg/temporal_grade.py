"""Audit the sealed training and held trajectories. Positive deltas favor the arm."""

import argparse
import csv
import json
from pathlib import Path

import numpy as np
from temporal_fit import STAGES, arrays, read
from temporal_operator import export_model, from_dict, predict
from temporal_trials import digest


def measure(rows, part, controls, reference):
    for group in ("all", *sorted({k.split("-")[0] for k in rows})):
        selected = [
            g for k, g in rows.items() if group == "all" or k.startswith(group + "-")
        ]
        for name in controls:
            effects = {}
            for key in ["root", *STAGES, "lower", "upper"]:
                # In a capped or failed root call there is no offered root price.
                delta = [
                    int(g[reference][key] or g[reference]["initial"])
                    - int(g[name][key] or g[name]["initial"])
                    for g in selected
                ]
                if key == "lower":
                    delta = [-d for d in delta]
                effects[key] = sum(delta)
                if key in ("s4", "lower"):
                    effects[key + "_wins"] = sum(i > 0 for i in delta)
                    effects[key + "_ties"] = delta.count(0)
                    effects[key + "_losses"] = sum(i < 0 for i in delta)
            record = {
                "panel": part,
                "group": group,
                "arm": name,
                "n": len(selected),
                **effects,
            }
            for key in (
                "chosen",
                "evaluated",
                "later",
                "calls",
                "matched",
                "adopted",
                "proofs",
                "root_work",
                "prefix_work",
                "preview_work",
                "request_work",
                "wall_ns",
            ):
                record[key] = sum(int(g[name][key]) for g in selected)
            yield record


def shuffled(test, model, d, x, y):
    """Negative control. Exchange entire histories only within one generator."""
    rng = np.random.default_rng(451879)
    if any(int(r["later"]) for g in test.values() for r in g.values()):
        raise ValueError("the single-fork shuffle needs a common continuation")
    cohorts = np.array([k.split("-")[0] for k in test])
    eligible = np.array([int(g["base"]["evaluated"]) for g in test.values()], bool)
    for draw in range(257):
        trial = x.copy()
        if draw:
            for kind in sorted(set(cohorts)):
                ids = np.flatnonzero(cohorts == kind)
                trial[ids, 6:] = x[rng.permutation(ids), 6:]
        forecast = predict(model, d, trial)[:, -1]
        choose = (forecast > 0) & eligible
        yield {
            "draw": draw,
            "chosen": int(choose.sum()),
            "saving": int(y[choose, -1].sum()),
            "mae": float(abs(forecast - y[:, -1]).mean()),
        }


def check(folder, menus=True):
    frozen = json.loads((folder / "models.json").read_bytes())
    for path, field in [
        (folder / "train.tsv", "train"),
        (folder / "PLAN.json", "plan"),
        (Path(__file__).with_name("temporal_operator.py"), "operator"),
    ]:
        if digest(path) != frozen[field]:
            raise ValueError(f"unmatched model input {path}")
    models = {k: from_dict(v) for k, v in frozen["models"].items()}
    tokens = json.loads((folder / "tokens.json").read_bytes())
    if {k: export_model(m) for k, m in models.items()} != tokens:
        raise ValueError("unmatched tokens")
    base = ["base", "expand"]
    training = read(folder, "train", base)
    arms = base + ["direction", "temporal", *tokens]
    test = read(folder, "test", arms)
    old = set(frozen["bases"])
    new = {g["base"]["basis"] for g in test.values()}
    if (
        new & old
        or len(new) != len(test)
        or old != {g["base"]["basis"] for g in training.values()}
    ):
        raise ValueError("duplicate or reused founder")
    d, x, y = arrays(test)
    details = []
    for arm, model in models.items():
        scores = predict(model, d, x)
        w = [int(a) for a in tokens[arm].split(",")[1:]]
        for i, (case, g) in enumerate(test.items()):
            vector = [int(a) for a in [*d[i], *x[i]]]
            raw = w[0] + sum(k * v for k, v in zip(w[1:], vector, strict=True))
            chose = int(g[arm]["chosen"])
            if chose != int(raw > 0 and int(g[arm]["evaluated"])):
                raise ValueError(f"native decision disagrees at {case}/{arm}")
            if not any(int(r["later"]) for r in g.values()):
                target = g["expand" if chose else "base"]
                if any(
                    target[k] != g[arm][k]
                    for k in [*STAGES, "literal", "lower", "upper"]
                ):
                    raise ValueError(f"trajectory disagrees at {case}/{arm}")
            details.append(
                {
                    "case": case,
                    "arm": arm,
                    "chosen": chose,
                    "integer": raw,
                    "quantization_flip": int(bool(raw > 0) != bool(scores[i, -1] > 0)),
                    **{f"y{j + 1}": v for j, v in enumerate(y[i])},
                    **{f"p{j + 1}": float(v) for j, v in enumerate(scores[i])},
                }
            )
    stats = list(measure(training, "train", base, "base"))
    stats.extend(measure(test, "held", arms, "base"))
    if menus:
        menu_arms = ["direct3", "history3"]
        menu = read(folder, "menus", menu_arms)
        if any(
            (g["direct3"]["basis"], g["direct3"]["source"])
            != (test[k]["base"]["basis"], test[k]["base"]["source"])
            for k, g in menu.items()
        ):
            raise ValueError("changed menu inputs")
        stats.extend(measure(menu, "menus", menu_arms, "direct3"))
    return stats, details, list(shuffled(test, models["operator"], d, x, y))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path)
    parser.add_argument("--out", type=Path)
    args = parser.parse_args()
    stats, details, shuffle = check(args.folder)
    dest = args.out or args.folder
    for name, rows in [
        ("summary", stats),
        ("predictions", details),
        ("shuffle", shuffle),
    ]:
        with (dest / f"{name}.tsv").open("x") as f:
            writer = csv.DictWriter(f, fieldnames=rows[0], delimiter="\t")
            writer.writeheader()
            writer.writerows(rows)
    for row in stats:
        if row["group"] == "all":
            print(
                *(
                    row[k]
                    for k in (
                        "panel",
                        "arm",
                        "n",
                        "s4",
                        "s4_wins",
                        "s4_losses",
                        "lower",
                        "chosen",
                        "proofs",
                    )
                )
            )


if __name__ == "__main__":
    main()
