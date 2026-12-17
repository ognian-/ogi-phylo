"""Pay the preregistered initial-state policies, with a restart after jobs two and four."""

import argparse
import sys
from pathlib import Path

from construct_panel_donors import call, seal
from foundry_panel_prefix import CASES, SEED, install
from frontier_actions import digest, ledger, read, require, table
from geo_actions import affinity
from memory_panel_plan import CLOCKS
from memory_panel_runs import lanes
from reach_panel_runs import pin
from response_schedule import save
from survive_predict import read_rows

BASE = ("ordinary", "path-first", "wide", "late1", "early1")
EXPOSE = ("path-pure", "pure-path")
GUIDED = (
    "greedy",
    "diversity",
    "compensation",
    "minimax",
    "spectral",
    "adaptive",
    "direct",
)
PLAN = {
    "seed": SEED,
    "n": 64,
    "source": "Bootstrap singleton observed physical 0.pb only. No hold or wide before assignment.",
    "controls": list(BASE),
    "expose": list(EXPOSE),
    "treatments": list(GUIDED),
    "starts": "ordinary late5, path-first early5, unaugmented late1 and early1. Wide before early5. Four physical admission methods, temporal spectral and direct early5 before early5. Controller chooses from available hybrid forecasts before jobs one and three. No access to other arm outcomes.",
    "jobs": "Two pairs, restart from paid grammar at job 2. Exposure on first 16 founders repeats (paths, pure) versus (pure, paths) twice using singleton calls and 5M path cap. Common two-pair early5 suffix from job 4 for everyone. Secondary independent early5 suffix from job 2 on first 16 founders.",
    "allowance": "Each restart gets unguided seed 788039. Proof cap 3M, verifier 120M per attempt, no optional candidates, native wide 2B. Equal cumulative native work at complete checkpoints. Include initial acquisition, offers, proof and verifier. External replay CPU separate. Charge proposal and model CPU separately.",
    "primary": "Compare path-first with ordinary, physical admissions and controller with path-first at 8 jobs and at 64M cumulative native work. Also 16/32/128/256M, complete checkpoints only. Paired per founder with bootstrap 5000 resamples seed 7719320.",
    "secondary": "Compare matched path and pure orders and common tails, gain reversals, actual producer realization, proof lower owner and whole-run CPU. Spectral vs direct and physical controls. No claims on historical records.",
    "isolation": "Controls launch before selection. No fresh optimizer results enter forecasts or controller development. Require policy and forecast locks before purchasing guided trajectories.",
}


def execute(q, spec, folder, after, cap, count, donors, cpu, check):
    snap = Path(spec["snapshot"])
    require(
        digest(snap / "COMMIT.txt") == spec["commit"]
        and digest(snap / "witness.pb") == spec["literal"]
        and digest(Path(spec["source"])) == spec["source_sha"],
        "unmatched snapshot",
    )
    exe = install(q) / "bin/larch3"
    helper = install(q) / "share/larch3/larch3_joint_replay.py"
    run = folder / "run"
    args = [
        exe,
        "joint",
        "--shared-grammar",
        "--source",
        spec["source"],
        "--grammar-snapshot",
        snap,
        "--out",
        run,
        "--unguided",
        "--rounds",
        max(1, count // 2),
        "--slice-jobs",
        min(2, count),
        "--seed",
        788039,
        "--proof-candidates",
        0,
        "--seconds",
        300,
        "--search-seconds",
        60,
        "--proof-work",
        3000000,
        "--proof-total-work",
        3000000,
        "--verify-work",
        120000000,
        "--proof-preflight",
        "--paths-after",
        after,
        "--path-work",
        cap,
    ]
    if donors == "wide":
        args += ["--construct", "wide", "--construct-work", 2000000000]
    else:
        for path in donors:
            args += ["--donor", path]
    solve = call(folder, args, cpu, "solve", (0, 3), check)
    replay = call(
        folder,
        [sys.executable, "-B", helper, run, "--larch3", exe],
        cpu,
        "check",
        (0,),
        check,
    )
    checked = read(folder / "check.stdout")
    endpoint = run / checked["grammar"]["snapshot"]
    new = {
        **spec,
        "snapshot": str(endpoint),
        "commit": digest(endpoint / "COMMIT.txt"),
        "literal": digest(endpoint / "witness.pb"),
        "admission": checked["grammar"]["total"],
    }
    jobs = []
    for e in ledger(run):
        if e["event"] == "search":
            jobs.extend(
                r for r in ledger(run / e["dir"]) if r["event"] == "enrichment-job"
            )
    require(
        len(jobs) == count and checked["best_checked"]["TOTAL"] == new["admission"],
        ("incomplete", folder),
    )
    data = {
        "after": after,
        "cap": cap,
        "count": count,
        "folder": str(folder),
        "ledger": digest(run / "LEDGER.jsonl"),
        "receipt": digest(folder / "check.stdout"),
        "initial_pin": spec["commit"],
        "end_pin": new["commit"],
        "solve_cpu": solve["cpu_s"],
        "check_cpu": replay["cpu_s"],
        "solve_wall_ns": solve["wall_ns"],
        "check_wall_ns": replay["wall_ns"],
        "rss_kib": max(solve["rss_kib"], replay["rss_kib"]),
    }
    return data, new, jobs


def fixed(arm, stage):
    if arm in EXPOSE:
        first = (stage % 2 == 0) == (arm == "path-pure")
        return (0 if first else "off"), 5000000, 1, None, []
    clock = {"ordinary": "late5", "late1": "late1", "early1": "early1"}.get(
        arm, "early5"
    )
    return *CLOCKS[clock], 2, None, "wide" if arm == "wide" and stage == 0 else []


def branch(q, spec, arm, cpu, check, action):
    case = spec["case"]
    root = q / "panel/branches" / case / arm
    out = []
    stage = 0
    history = []
    previous = []
    now = spec

    def segment(offset, suffix, after, cap, n, parent, donors):
        folder = root / (f"tail{offset}" if suffix else f"step{offset}")
        entry, current, jobs = execute(
            q, now, folder, after, cap, n, donors, cpu, check
        )
        out.append(
            {
                "case": case,
                "arm": arm,
                "stage": offset,
                "tail": int(suffix),
                "parent": parent or "",
                **entry,
            }
        )
        return current, jobs

    while stage < 4:
        after, cap, n, parent, donors = action(stage, now, history, previous)
        now, jobs = segment(stage, False, after, cap, n, parent, donors)
        history.extend(jobs)
        if parent:
            previous.append(parent)
        stage += n
        if stage == 2 and case in CASES[:16]:
            segment(2, True, 0, 5000000, 4, None, [])
    segment(4, True, 0, 5000000, 4, None, [])
    return out


def launch(q, cpus, label, check):
    root = q / "panel"
    pin(root / "initial.json")
    save(root / "plan.json", PLAN, check)
    specs = read_rows(root / "roster.tsv")
    require([s["case"] for s in specs] == list(CASES), "cohort mismatch")
    pins = [
        root / "initial.json",
        root / "roster.tsv",
        root / "plan.json",
        Path(__file__),
        Path(__file__).with_name("foundry_panel_prefix.py"),
    ]
    if label == "controls":
        tasks = [
            (s, arm)
            for s in specs
            for arm in BASE + (EXPOSE if s["case"] in CASES[:16] else ())
        ]

        def pay(task, cpu):
            s, arm = task
            return branch(q, s, arm, cpu, check, lambda stage, *_: fixed(arm, stage))
    else:
        from foundry_panel_choose import setup

        tasks, pay, extra = setup(q, specs, check, label)
        pins.extend(extra)
    lock = root / (label + "-launch.json")
    seal(lock, pins, check)
    print(label, len(tasks), digest(lock), flush=True)
    records = [r for group in lanes(tasks, cpus, pay) for r in group]
    target = root / (label + "-calls.tsv")
    table(target, records, check=check or target.exists())
    print(label, len(records), digest(target), flush=True)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("q", type=Path)
    p.add_argument("label", choices=["controls", "guided"])
    p.add_argument("--cpus", default="0,1,2,3")
    p.add_argument("--check", action="store_true")
    a = p.parse_args()
    launch(a.q.resolve(), affinity(a.cpus), a.label, a.check)
