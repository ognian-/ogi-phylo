"""Intervene unconditionally with the same compensation pair immediately before job three."""

import argparse
from pathlib import Path

from construct_panel_donors import seal
from foundry_panel_runs import CASES, execute
from frontier_actions import digest, read, require, table
from geo_actions import affinity
from memory_panel_runs import lanes
from reach_panel_runs import pin
from response_schedule import save
from survive_predict import read_rows

PLAN = {
    "population": "All 64 seed 7719320 owners after the initial panel. Exploratory paired test.",
    "delay": "Reuse the fully charged path-first first pair with no donor. Immediately before job three deliver the two compensation donors in the same order used initially. Preserve early5 at every stage and the common four-job suffix.",
    "control": "Original compensation immediately and path-first without donors. Same funding, menu cost and proof accounting. Fresh solve and external replay at every new restart.",
    "primary": "Earlier compensation minus delayed at job eight and at 64M native units with 5000 whole-founder bootstrap draws seed 7719320. Report delivery, stability and stagewise gains plus tariff sensitivities.",
}


def execute_delay(q, s, offer, previous, cpu, check):
    case = s["case"]
    old = Path(previous["folder"])
    endpoint = old / "run/search-000000"
    require(
        digest(old / "check.stdout") == previous["receipt"]
        and digest(old / "run/LEDGER.jsonl") == previous["ledger"]
        and digest(endpoint / "COMMIT.txt") == previous["end_pin"],
        "missing path prefix",
    )
    now = {
        **s,
        "snapshot": str(endpoint),
        "commit": previous["end_pin"],
        "literal": digest(endpoint / "witness.pb"),
        "admission": read(old / "check.stdout")["grammar"]["total"],
    }
    donors = []
    for field in ("neutral", "child"):
        require(digest(Path(offer[field])) == offer[field + "_sha"], "missing donor")
        donors.append(offer[field])
    out = []
    for stage, name, n in ((2, "step2", 2), (4, "tail4", 4)):
        folder = q / "delay/branches" / case / name
        record, now, _ = execute(
            q, now, folder, 0, 5000000, n, donors if stage == 2 else [], cpu, check
        )
        out.append(
            {
                "case": case,
                "arm": "delay",
                "stage": stage,
                "segment": name,
                "tail": int(stage == 4),
                "parent": offer["parent"] if stage == 2 else "",
                **record,
            }
        )
    return out


def launch(q, cpus, check):
    base = q / "panel"
    target = q / "delay"
    if not check:
        target.mkdir(exist_ok=True)
    save(target / "plan.json", PLAN, check)
    seals = [base / "audit.json", base / "initial.json", q / "policy/lock.json"]
    for path in seals:
        pin(path)
    scripts = [Path(__file__), Path(__file__).with_name("foundry_panel_runs.py")]
    seal(target / "start.json", [*seals, *scripts, target / "plan.json"], check)
    specs = read_rows(base / "roster.tsv")
    initial = {
        r["case"]: r
        for r in read_rows(base / "controls-calls.tsv")
        if r["arm"] == "path-first" and r["stage"] == "0"
    }
    offers = {
        r["case"]: r
        for r in read_rows(q / "policy/offers.tsv")
        if r["method"] == "compensation"
    }
    require(
        [s["case"] for s in specs] == list(CASES)
        and set(CASES) == set(offers) == set(initial),
        "incomplete starts",
    )

    def pay(s, cpu):
        case = s["case"]
        return execute_delay(q, s, offers[case], initial[case], cpu, check)

    out = [r for group in lanes(specs, cpus, pay) for r in group]
    path = target / "calls.tsv"
    table(path, out, check=check or path.exists())
    print(len(out), digest(path))


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("q", type=Path)
    p.add_argument("--cpus", default="4,5,6,7,8,9,10,11")
    p.add_argument("--check", action="store_true")
    a = p.parse_args()
    launch(a.q.resolve(), affinity(a.cpus), a.check)
