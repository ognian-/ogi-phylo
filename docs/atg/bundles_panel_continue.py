"""Pay all matched suffixes only after the challenger choices are immutable."""

import argparse
from pathlib import Path
from unittest.mock import patch

import foundry_panel_runs as runs
from bundles_panel_starts import ARMS, CASES, METHODS, folder, install
from construct_panel_donors import seal
from frontier_actions import digest, ledger, require, table
from geo_actions import affinity
from memory_panel_runs import lanes
from reach_panel_runs import pin
from response_schedule import save
from survive_predict import read_rows

LONG = {
    "control": "Single static arm from the start. Continue each through 20 jobs to equal the opportunity of four pairs then two six-job suffixes. Three additional early5 four-job restarts per static policy. Compare at same native charge and 20 jobs. Compensation is the designated historical champion.",
    "arms": list(ARMS),
}
SCHEDULE = {
    "suffix": ((2, "step2", 2), (4, "tail4", 4)),
    "long": ((8, "tail8", 4), (12, "tail12", 4), (16, "tail16", 4)),
}


def choices(q):
    root = q / "panel"
    prefix = read_rows(root / "prefix.tsv")
    leaders = {
        c: min((int(r["score"]), r["arm"]) for r in prefix if r["case"] == c)[1]
        for c in CASES
    }
    data = read_rows(q / "clock/decisions.tsv")
    selected = {}
    for r in data:
        c = r["case"]
        key = c, r["method"]
        require(
            key not in selected
            and r["incumbent"] == leaders[c]
            and r["parent"] in ARMS
            and r["parent"] != r["incumbent"],
            ("unmatched decision", r),
        )
        selected[key] = r["parent"]
    require(
        set(selected) == {(c, m) for c in CASES for m in METHODS},
        "incomplete decisions",
    )
    return leaders, selected


def pay(q, task, label, cpu, check):
    spec, prefix = task
    case, arm = spec["case"], prefix["arm"]
    previous = Path(prefix["snapshot"])
    require(
        digest(previous / "COMMIT.txt") == prefix["end_pin"]
        and digest(previous / "witness.pb") == prefix["literal"],
        "prefix mismatch",
    )
    now = {
        **spec,
        "snapshot": str(previous),
        "commit": prefix["end_pin"],
        "literal": prefix["literal"],
        "admission": int(prefix["score"]),
    }
    entries = []
    for offset, name, count in SCHEDULE[label]:
        path = folder(q, case, arm, name)
        entry, current, _ = runs.execute(
            q, now, path, 0, 5000000, count, [], cpu, check
        )
        require(
            now["admission"]
            == next(c["total"] for c in ledger(path / "run") if c["event"] == "commit"),
            "unstable import",
        )
        entries.append(
            {
                "case": case,
                "arm": arm,
                "offset": offset,
                "segment": name,
                "snapshot": current["snapshot"],
                "literal": current["literal"],
                "score": current["admission"],
                **entry,
            }
        )
        now = current
    return entries


def launch(q, label, cpus, check):
    root = q / "panel"
    locks = [
        root / "none-start.json",
        root / "donors-start.json",
        q / "clock/lock.json",
    ]
    for path in locks:
        pin(path)
    choices(q)
    save(root / "long-plan.json", LONG, check)
    pins = [
        *locks,
        root / "prefix.tsv",
        q / "clock/decisions.tsv",
        Path(__file__),
        root / "long-plan.json",
    ]
    specs = {r["case"]: r for r in read_rows(root / "roster.tsv")}
    if label == "suffix":
        prefixes = read_rows(root / "prefix.tsv")
    else:
        pin(root / "suffix-start.json")
        pins.extend([root / "suffix-start.json", root / "suffix.tsv"])
        prefixes = [
            r for r in read_rows(root / "suffix.tsv") if r["segment"] == "tail4"
        ]
    require(len(prefixes) == len(CASES) * len(ARMS), "prefix coverage")
    # Keep one full cohort contiguous for independent controls and monitoring.
    order = ARMS if label == "suffix" else ("compensation", "none", "natural", "shared")
    tasks = [(specs[r["case"]], r) for a in order for r in prefixes if r["arm"] == a]
    seal(root / (label + "-start.json"), pins, check)
    with patch.object(runs, "install", install):
        records = [
            item
            for group in lanes(
                tasks, cpus, lambda task, cpu: pay(q, task, label, cpu, check)
            )
            for item in group
        ]
    target = root / (label + ".tsv")
    table(target, records, check=check or target.exists())
    print(target, len(records), digest(target), flush=True)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("q", type=Path)
    p.add_argument("label", choices=["suffix", "long"])
    p.add_argument("--cpus", default="9,10,11,12")
    p.add_argument("--check", action="store_true")
    a = p.parse_args()
    launch(a.q.resolve(), a.label, affinity(a.cpus), a.check)
