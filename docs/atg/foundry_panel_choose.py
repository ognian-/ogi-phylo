"""Cross locked held decisions and exact admissions, sharing byte-identical paid calls."""

from collections import defaultdict
from pathlib import Path

from foundry_control import choose
from foundry_panel_runs import GUIDED, branch
from frontier_actions import digest, require, table
from reach_panel_runs import pin
from survive_predict import read_rows


def selection(arm, menu, predictions):
    if arm in ("direct", "spectral"):
        result = [
            r["parent"]
            for r in predictions
            if r["schedule"] == "early5" and r["method"] == arm
        ]
    else:
        result = [r["parent"] for r in menu if r["method"] == arm]
    require(len(result) == 1, "missing fixed choice")
    return result[0]


def setup(q, specs, check, label):
    root = q / "panel"
    locks = [q / "policy/lock.json", q / "time/lock.json"]
    for path in locks:
        pin(path)
    pins = [
        *locks,
        q / "policy/offers.tsv",
        q / "time/decisions.tsv",
        Path(__file__),
        Path(__file__).with_name("foundry_control.py"),
    ]
    menus = defaultdict(list)
    forecasts = defaultdict(list)
    by_id = {}
    for r in read_rows(q / "policy/offers.tsv"):
        key = r["case"], r["parent"]
        require(key not in by_id, "collision")
        for field in ("neutral", "child"):
            require(digest(Path(r[field])) == r[field + "_sha"], "donor drift")
        by_id[key] = r
        menus[r["case"]].append(r)
    for r in read_rows(q / "time/decisions.tsv"):
        forecasts[r["case"]].append(r)
    rows = []
    tasks = []
    for spec in specs:
        case = spec["case"]
        seen = {}
        for arm in GUIDED:
            if arm == "adaptive":
                parent = None
                actual = arm
            else:
                parent = selection(arm, menus[case], forecasts[case])
                r = by_id[case, parent]
                key = r["neutral_sha"], r["child_sha"]
                actual = seen.setdefault(key, arm)
            if actual == arm:
                tasks.append((spec, arm, parent))
            rows.append(
                {"case": case, "arm": arm, "actual": actual, "parent": parent or ""}
            )
    path = root / (label + "-map.tsv")
    table(path, rows, check=check or path.exists())
    pins.append(path)

    def pay(task, cpu):
        spec, arm, initial = task
        case = spec["case"]

        def action(stage, now, history, previous):
            if arm == "adaptive":
                after, cap, parent = choose(
                    {
                        "case": case,
                        "stage": stage,
                        "initial": int(spec["admission"]),
                        "score": int(now["admission"]),
                        "offers": menus[case],
                        "forecasts": forecasts[case],
                        "history": history,
                        "previous": previous,
                    }
                )
            else:
                after, cap, parent = 0, 5000000, initial if stage == 0 else None
            donors = []
            if parent:
                r = by_id[case, parent]
                donors = [r["neutral"], r["child"]]
            return after, cap, 2, parent, donors

        return branch(q, spec, arm, cpu, check, action)

    return tasks, pay, pins
