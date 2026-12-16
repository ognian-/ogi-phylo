"""Exploratory fallback sensitivity after observing the transfer failures."""

import argparse
import csv
from pathlib import Path

import numpy as np
from adapt_value_grade import apply, table
from adapt_value_lock import ACTIONS, MODES, PRIOR, inputs, publish, read, require, sha


def reserve(arms, cap, match, quoted, fixed, preview, weights, feedback):
    """Continue after unseen feedback using only observations already bought."""
    arms = list(arms)
    while len(arms) < cap and match != "stop":
        if match == "fixed":
            candidate = next((x for x in fixed if x not in arms), None)
            if candidate is None:
                break
        else:
            ids = [ACTIONS.index(x) for x in arms]
            known = np.array([feedback(x) for x in arms])
            base = min(known[:, -1])
            keep = np.ones(len(weights), bool)
            if match == "prefix":
                for step in range(known.shape[1]):
                    narrower = keep & (preview[:, ids, step] == known[:, step]).all(1)
                    if not narrower.any():
                        break
                    keep = narrower
            delta = weights[keep] @ np.maximum(0, base - preview[keep, :, -1])
            candidate = max(
                (x for x in quoted if x not in arms),
                key=lambda x: delta[ACTIONS.index(x)],
            )
            if delta[ACTIONS.index(candidate)] <= 0:
                break
        arms.append(candidate)
    return arms


def study(root, cohort, panel):
    history = cohort == "history"
    directory = root / "value" / cohort
    payload = directory / "policies.json"
    require(sha(payload) == read(directory / "freeze.json")["policy"], "policy pin")
    source = root.parent / PRIOR if history else root
    with (source / "schedule" / panel / "actions/held.tsv").open() as fp:
        raw = list(csv.DictReader(fp, delimiter="\t"))
    menu = {(r["case"], r["candidate_id"]): r for r in raw}
    mode = "producer" if panel == "producer" else "oracle"
    count = 32 if history else 48 if panel == "producer" else 96
    require(len(menu) == len(raw) == count * 12, "incomplete transfer menu")
    entries = [r for r in read(payload) if r["panel"] == mode]
    f, w, v, _ = inputs(root, cohort)
    steps, observe = MODES[mode]
    names = ("arrival", "search1", "search2", "search3", "search4")
    rows = []
    for entry in entries:
        case = entry["case"]
        i = int(case.split("-")[1])
        if i >= count:
            continue
        observed = {a: [int(menu[case, a][names[k]]) for k in observe] for a in ACTIONS}
        preview = v[i][:, :, steps]
        plans = entry["plans"]
        chosen, absent = apply(plans["trajectory"], observed.__getitem__)
        score = {k: int(menu[case, k]["literal"]) for k in ACTIONS}
        for rule in ("stop", "fixed", "clipped", "prefix"):
            arms = chosen
            if absent:
                arms = reserve(
                    chosen,
                    entry["cap"],
                    rule,
                    f[i]["queue"]["full"],
                    plans["fixed"]["fixed"],
                    preview,
                    w[i],
                    observed.__getitem__,
                )
            require(len(arms) == len(set(arms)) <= entry["cap"], "invalid backup")
            rows.append(
                {
                    "cohort": cohort,
                    "panel": panel,
                    "case": case,
                    "cap": entry["cap"],
                    "rule": rule,
                    "absent": int(absent),
                    "calls": len(arms),
                    "extra": len(arms) - len(chosen),
                    "gap": min(score[a] for a in arms) - min(score.values()),
                    "saved": min(score[a] for a in chosen)
                    - min(score[a] for a in arms),
                    "actions": ",".join(arms),
                }
            )
    return rows


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    outputs = []
    for cohort, panel in (
        ("history", "triple"),
        ("history", "producer"),
        ("fresh", "producer"),
    ):
        result = study(args.archive.resolve(), cohort, panel)
        outputs.extend(result)
        for cap in (2, 3):
            for rule in ("stop", "fixed", "clipped", "prefix"):
                selected = [r for r in result if r["cap"] == cap and r["rule"] == rule]
                print(
                    cohort,
                    panel,
                    cap,
                    rule,
                    {
                        k: sum(r[k] for r in selected)
                        for k in ("absent", "extra", "saved", "gap")
                    },
                )
    publish(args.archive / "value/guard.tsv", table(outputs), args.check)
    pure = study(args.archive.resolve(), "fresh", "oracle")
    publish(args.archive / "value/guard_pure.tsv", table(pure), args.check)
