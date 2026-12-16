"""Pay the fixed controls in isolation, then cross every frozen nomination with all clocks."""

import argparse
from concurrent.futures import ThreadPoolExecutor
from itertools import product
from pathlib import Path
from queue import Empty, SimpleQueue

from construct_panel_donors import seal
from frontier_actions import digest, read, require, table
from geo_actions import affinity
from memory_panel_plan import CLOCKS, CONTROLS, PLAN, SEED, install
from reach_panel_runs import CAP, pin
from shift_policy_prefix import dispatch
from survive_predict import read_rows


def lanes(tasks, cpus, pay):
    queue = SimpleQueue()
    for j, item in enumerate(tasks):
        queue.put((j, item))

    def lane(cpu):
        entries = []
        while True:
            try:
                j, item = queue.get_nowait()
            except Empty:
                break
            entries.append((j, pay(item, cpu)))
            if len(entries) % 40 == 0:
                print(cpu, len(entries), flush=True)
        return entries

    with ThreadPoolExecutor(len(cpus)) as pool:
        return [
            r
            for _, r in sorted(pair for batch in pool.map(lane, cpus) for pair in batch)
        ]


def jobs(m, controls, check):
    root = m / "panel"
    prefix = m / "policy/roster.tsv"
    files = [root / "registration.json", root / "start.json", m / "policy/prefix.json"]
    for path in files:
        pin(path)
    files.extend(
        [
            prefix,
            Path(__file__),
            Path(__file__).with_name("memory_panel_plan.py"),
            Path(__file__).with_name("shift_policy_prefix.py"),
        ]
    )
    roster = read_rows(prefix)
    require(
        read(root / "plan.json") == PLAN
        and len(roster) == len({r["case"] for r in roster}) == 64
        and all(int(r["seed"]) == SEED and r["candidate_id"] == "hold" for r in roster),
        "unexpected population",
    )
    if controls:
        population = [
            (s, {"case": s["case"], "parent": arm})
            for s, arm in product(roster, CONTROLS)
        ]
        label = "controls"
    else:
        from memory_panel_lock import nominations

        population, pins = nominations(m, roster)
        files.extend(pins)
        label = "choices"
    tasks = [(s, r, clock) for (s, r), clock in product(population, CLOCKS)]
    seal(root / (label + "-launch.json"), files, check)
    return tasks


def location(m, case, arm, clock):
    return m / "panel/branches" / case / arm / clock


def purchase(m, task, cpu, check):
    s, r, clock = task
    case, arm = r["case"], r["parent"]
    target = location(m, case, arm, clock)
    after, cap = CLOCKS[clock]
    args = ["--paths-after", str(after), "--path-work", str(cap)]
    if arm not in CONTROLS:
        args += ["--donor", r["neutral"], "--donor", r["child"]]
    elif arm == "larger":
        args += ["--construct", arm, "--construct-work", str(CAP)]
    calls = dispatch(target, install(m), s, cpu, check, args, 4)
    # Store only opaque digests and timing until the selectors are locked.
    return {
        "case": case,
        "parent": arm,
        "schedule": clock,
        "ledger": digest(target / "run/LEDGER.jsonl"),
        "receipt": digest(target / "check.stdout"),
        "solve_cpu": calls[0]["cpu_s"],
        "check_cpu": calls[1]["cpu_s"],
        "solve_wall_ns": calls[0]["wall_ns"],
        "check_wall_ns": calls[1]["wall_ns"],
        "rss_kib": max(c["rss_kib"] for c in calls),
    }


def main(m, cpus, controls, check):
    tasks = jobs(m, controls, check)
    label = "controls" if controls else "choices"
    print(
        "locked", len(tasks), digest(m / "panel" / (label + "-launch.json")), flush=True
    )
    records = lanes(tasks, cpus, lambda task, cpu: purchase(m, task, cpu, check))
    path = m / "panel" / (label + "-calls.tsv")
    table(path, records, check=check or path.exists())
    print(path, len(records), digest(path), flush=True)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--cpus", required=True)
    cli.add_argument("--controls", action="store_true")
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    main(args.archive.resolve(), affinity(args.cpus), args.controls, args.check)
