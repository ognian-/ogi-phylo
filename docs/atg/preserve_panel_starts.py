"""Pay all four two-job prefixes and publish only predecision data."""

import argparse
from pathlib import Path
from unittest.mock import patch

import foundry_panel_runs as runs
from construct_panel_donors import seal
from directed_oracle import native, parse_tree
from foundry_panel_audit import segment
from frontier_actions import digest, ledger, require, table
from geo_actions import affinity
from memory_panel_runs import lanes
from preserve_panel_prefix import CASES, SEED, install
from reach_panel_runs import pin
from response_schedule import save
from survive_predict import read_rows

ARMS = ("shared", "compensation", "none", "natural")
OLD_ORDER = ("none", "compensation", "natural", "shared")
METHODS = ("fixed", "price", "linear", "residual", "shuffle")
CAPS = (64, 128, 256, 512)
PLAN = {
    "seed": SEED,
    "n": 64,
    "initial": "Fresh original singleton starts with verified native grammar bootstrap. Use the fixed previous bundles release. Unguided seed 788039, pair of jobs at 5M paths first. Each restart 3M proof work and 120M internal verification per attempt.",
    "prefix": list(ARMS),
    "methods": list(METHODS),
    "previous": list(OLD_ORDER),
    "allocation": "Acquire shared first. Pin adaptive opening code after first prefix and before any additional prefixes. Use only purchased prefixes in each decision. Freeze all choices by budget before suffixes. Purchase all counterfactual branches afterwards. Alternate incumbent pair, optional challenger pair, incumbent common four-job tail, optional challenger common four-job tail.",
    "accounting": "Charge the common initial acquisition once, then each activated physical branch including its discarded prefix. Retain independent best literal and proof among published checkpoints. No donor excluded unless its price cannot be reached at this budget. Model and Python menu costs explicit sensitivity tariff. External verification CPU separate.",
    "primary": "Compare adaptive opening vs fixed, price and single-arm controls at 256M total native units per founder, with 64,128,512M sensitivities. Compare shared first with the previous order for full acquisition. Include leader-only continuation, all four and 20-job shared baseline. Use 256M decisions for uncapped follow-through. Whole founders paired, 5000 resamples seed 7719322.",
    "caps_m": list(CAPS),
}


def folder(q, case, arm, name):
    return q / "panel/branches" / case / arm / name


def audit(path, spec, previous):
    graph = native(Path(spec["source"]))
    obs, *_ = parse_tree(graph, literal=True)
    return segment(path, spec, previous, (graph.reference, obs))


def purchase(q, task, cpu, check):
    spec, arm, offer = task
    case = spec["case"]
    path = folder(q, case, arm, "step0")
    donors = []
    if offer:
        for key in ("neutral", "child"):
            source = Path(offer[key])
            require(digest(source) == offer[key + "_sha"], "donor changed")
            donors.append(source)
    entry, now, _ = runs.execute(q, spec, path, 0, 5000000, 2, donors, cpu, check)
    summary, _, jobs, child = audit(path, spec, Path(spec["snapshot"]))
    require(
        child == Path(now["snapshot"]) and summary["before"] == int(spec["admission"]),
        "mismatched first pair",
    )
    for j, donor in enumerate(donors):
        require(
            digest(path / "run" / f"donor-{j:06}.pb") == digest(donor), "donor order"
        )
    admitted = sum(
        e["reason"] == "donor" and e["accepted"]
        for e in ledger(path / "run")
        if e["event"] == "commit"
    )
    best = max(int(spec["floor"] or 0), int(summary["lower"] or 0))
    return {
        "case": case,
        "arm": arm,
        "start": summary["before"],
        "arrival": summary["admission"],
        "score": summary["score"],
        "proof": best or "",
        "j1": jobs[0]["gain"],
        "j2": jobs[1]["gain"],
        "paths": sum(j["kind"] == "paths" for j in jobs),
        "paid": sum(j["kind"] == "paid" for j in jobs),
        "accepted": admitted,
        "snapshot": str(child),
        "literal": now["literal"],
        **entry,
        **summary,
    }


def launch(q, cpus, label, check):
    root = q / "panel"
    pin(root / "initial.json")
    save(root / "plan.json", PLAN, check)
    files = [
        root / "initial.json",
        root / "roster.tsv",
        root / "plan.json",
        Path(__file__),
        Path(runs.__file__),
        Path(__file__).with_name("preserve_panel_prefix.py"),
        Path(__file__).with_name("foundry_panel_audit.py"),
    ]
    specs = read_rows(root / "roster.tsv")
    require([s["case"] for s in specs] == list(CASES), "wrong roster")
    lock = q / "paired/lock.json"
    pin(lock)
    data = q / "paired/offers.tsv"
    files += [lock, data, q / "race/plan.json"]
    menu = {(r["case"], r["method"]): r for r in read_rows(data)}
    if label == "shared":
        tasks = [(s, "shared", menu[s["case"], "shared"]) for s in specs]
    else:
        pin(root / "shared-start.json")
        files += [
            root / "shared-start.json",
            root / "shared.tsv",
            q / "race/opening.json",
        ]
        tasks = [
            (s, a, None if a == "none" else menu[s["case"], a])
            for s in specs
            for a in ARMS[1:]
        ]
    seal(root / (label + "-start.json"), files, check)
    with patch.object(runs, "install", install):
        records = lanes(tasks, cpus, lambda task, cpu: purchase(q, task, cpu, check))
    path = root / (label + ".tsv")
    table(path, records, check=check or path.exists())
    if label != "shared":
        allrows = {
            (r["case"], r["arm"]): r
            for r in read_rows(root / "shared.tsv") + read_rows(path)
        }
        ordered = [allrows[case, a] for case in CASES for a in ARMS]
        path = root / "prefix.tsv"
        if not check and not path.exists():
            staging = root / "prefix.part"
            table(staging, ordered)
            staging.rename(path)
        table(path, ordered, check=True)
    print(path, digest(path), flush=True)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("q", type=Path)
    p.add_argument("label", choices=["shared", "donors"])
    p.add_argument("--cpus", default="8,9,10,11")
    p.add_argument("--check", action="store_true")
    a = p.parse_args()
    launch(a.q.resolve(), affinity(a.cpus), a.label, a.check)
