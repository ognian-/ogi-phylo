"""Fresh replication with the same held prefix protocol on seed 7719317."""

import argparse
from pathlib import Path
from unittest.mock import patch

import diverge_actions
import response_fresh
import response_work
import shift_confirm_prefix as prefix
import shift_panel
from construct_panel_donors import lanes, seal
from frontier_actions import digest, read, require, table, write
from geo_actions import affinity
from next_fresh import CASES
from response_schedule import save
from survive_predict import read_rows

SEED = 7719317


CONTROLS = ("ordinary", "larger", "active", "propagate")
PREDECESSOR = "atg-resume.GAZBbePV"
STUDY = {
    "seed": SEED,
    "input": "All 64 new founders. Fixed hold for two slices of two jobs. Construct wide once then restore each admitted checkpoint for every arm.",
    "controls": list(CONTROLS),
    "arms": "All neutral NNI parents with one cheapest strict continuation apiece, per temporal plan. Admit both literals. Fall back to ordinary on empty menus. Keep every founder for decisions. No use of test continuations before forecast lock.",
    "schedule": "Unguided seed 788039. Ordinary paths after 5. Four rounds of two jobs. 3M cumulative proof production and 120M verification per attempt. Allow 2B construction work per native control. Replay all branches independently.",
    "primary": "Score regret within the offered parent menu at eight jobs for direct and filtered selections, paired by founder. Operator estimands and arms fixed in spectral plan. Keep all signed differences. Report disagreement subsets, incl adverse changes.",
    "secondary": "Report admission, two, four and eight job trajectories of the controls and a cheapest publication rule (ties by parent ID). Separate offline menu acquisition, native suffix work, CPU, producer and proof spending. Track strongest surviving verified lower endpoints. Use 5000 whole-founder bootstrap resamples with seed 7719317 for control comparisons.",
    "locks": "Pin temporal and spectral designs before generation. Require temporal/lock.json and spectral/freeze.json before evaluating any suffix.",
}


def install(q):
    return q.parent / PREDECESSOR / "final/install"


def make(job):
    response_fresh.geo.gen.SEED = SEED
    return response_fresh.geo.gen.make(job)


def prepare(q, workers):
    previous = q.parent / PREDECESSOR
    prior = previous / "panel/fresh"
    old = read(prior / "actions/held/PLAN.json")
    earlier = read(prior / "actions/held/founders.json")
    roots = [Path(key) for key in old["prior"]] + [prior]
    sizes = tuple(len(earlier["previous"][str(r)]) for r in roots[:-1]) + (len(CASES),)
    require(sum(sizes) == 1984 and old["seed"] == SEED - 1, "wrong predecessor")
    fresh = q / "panel/fresh"
    with patch.multiple(response_fresh.geo, CASES=CASES, make=make):
        response_fresh.geo.generate(fresh, workers)
    folder = fresh / "actions/held"
    folder.mkdir(parents=True)
    with patch.multiple(
        diverge_actions, CASES=CASES, SEED=SEED, PRIOR=sizes, BRANCHES=12 * len(CASES)
    ):
        write(folder / "founders.json", diverge_actions.roster(fresh, roots))
        plan = diverge_actions.design(fresh, roots, previous / "final/install")
    plan["settings"] = old["settings"]
    plan["jobs"] = {key: plan["jobs"][key] for key in old["jobs"]}
    for path in (Path(__file__), prior / "actions/held/PLAN.json"):
        plan["pins"][str(path)] = digest(path)
    write(folder / "PLAN.json", plan)


def main(q, cpus, check):
    root = q / "panel"
    planfile = root / "fresh/actions/held/PLAN.json"
    root.mkdir(exist_ok=True)
    save(q / "panel/plan.json", STUDY, check)
    files = [
        q / "temporal/plan.json",
        q / "spectral/plan.json",
        q / "panel/plan.json",
        Path(__file__),
        Path(shift_panel.__file__),
        Path(prefix.__file__),
        install(q) / "bin/larch3",
        install(q) / "share/larch3/larch3_joint_replay.py",
        Path(response_work.__file__),
    ]
    seal(root / "registration.json", files, check)
    if not check and not planfile.exists():
        prepare(q, len(cpus))
    plan = read(planfile)
    with patch.object(shift_panel, "SEED", SEED):
        shift_panel.validate(plan)
    seal(root / "start.json", [planfile, *files, root / "registration.json"], check)
    rows = lanes(
        CASES, cpus, lambda case, cpu: shift_panel.acquire(root, plan, case, cpu, check)
    )
    path = root / "snapshots.tsv"
    table(path, rows, check=check or path.exists())
    print(path, len(rows), digest(path), flush=True)
    require(
        len(rows) == len({r["case"] for r in rows}) == 64
        and all(r["candidate_id"] == "hold" for r in rows),
        "hold roster",
    )
    folder = q / "policy"
    folder.mkdir(exist_ok=True)
    seal(folder / "prefix.json", [root / "start.json", path, *files], check)
    with patch.multiple(prefix, PLAN={"seed": SEED}, previous=lambda _: install(q)):
        results = lanes(
            read_rows(path), cpus, lambda row, cpu: prefix.obtain(q, row, cpu, check)
        )
    out = folder / "roster.tsv"
    table(out, results, check=check or out.exists())
    print(out, len(results), digest(out), flush=True)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--cpus", required=True)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    main(args.archive.resolve(), affinity(args.cpus), args.check)
