"""Run equal-budget portfolios prospectively, then launch missing controls.

No selected action draws any information from a sibling's score. Only a
policy's own completed charges can stop its predeclared sequence early.
One invocation serves coincident requests on an identical menu. Independent
policies pay its entire bill. The oracle pass starts only after all dispatch
logs in that panel are closed.
"""

import argparse
import os
import queue
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

import response_work
from frontier_actions import digest, read, require, table, write
from geo_actions import affinity
from response_schedule_lock import (
    ALL,
    BUDGET,
    CASES,
    CONTROLS,
    EXTRA,
    GATE,
    tariff,
)

PANELS = ("oracle", "triple", "producer")


def dispatch(forecast, fetch):
    """Call fetch only after debiting prediction and reserving the next call."""
    outcomes = {}
    events = []
    for mode, (ceiling, gate) in BUDGET.items():
        for policy in CONTROLS:
            charges = tariff(forecast["forecast_ns"][policy])
            arms = forecast["queue"][policy]
            require(
                len(arms) == len(set(arms)) and set(arms) <= set(ALL), "invalid arm"
            )
            spent = charges
            for index, name in enumerate(arms):
                if spent + gate > ceiling:
                    break
                if name not in outcomes:
                    outcomes[name] = fetch(name, mode, policy, spent)
                result = outcomes[name]
                replay = tariff(round(result["check_cpu"] * 1e9))
                bill = result["work"] + (replay if mode == "joint" else 0)
                require(
                    0 < result["work"] <= GATE and spent + bill <= ceiling,
                    "budget exceeded",
                )
                events.append(
                    {
                        "budget": mode,
                        "policy": policy,
                        "index": index,
                        "name": name,
                        "before": spent,
                        "bill": bill,
                        "after": spent + bill,
                    }
                )
                spent += bill
            require(spent > charges, "no affordable action")
    return events, outcomes


def panel_plan(q, panel):
    plan = read(q / "fresh/actions/held/PLAN.json")
    if panel == "producer":
        plan["settings"] = response_work.secondary(plan["settings"])
    if panel == "triple":
        plan["pins"].update(read(q / "schedule/freeze.json")["pins"])
        for job in plan["jobs"].values():
            if job["case"] in EXTRA:
                job["next"] = str(
                    q / "schedule/triple/physical/inputs" / job["case"] / "4.pb"
                )
    return plan


def validate(q):
    spec = read(q / "schedule/freeze.json")
    pin = {**spec["pins"], **panel_plan(q, "oracle")["pins"]}
    for path, code in pin.items():
        require(digest(Path(path)) == code, "changed pin " + path)
    for k, v in spec["source"].items():
        require(digest(Path(__file__).with_name(k)) == v, "changed forecast code")
    return {
        "scheduling": digest(q / "schedule/freeze.json"),
        "intervention": digest(q / "intervene/freeze.json"),
        "dispatcher": digest(Path(__file__)),
        "work": digest(Path(response_work.__file__)),
    }


def save(path, data, check):
    if not check and not path.exists():
        write(path, data)
    require(read(path) == data, "changed record " + str(path))


def execute(q, panel, cpus, check=False):
    base = q / "schedule" / panel
    base.mkdir(exist_ok=True)
    save(base / "start.json", validate(q), check)
    cases = CASES if panel == "oracle" else EXTRA
    plans = {f["case"]: f for f in read(q / "schedule/forecast.json")}
    design = panel_plan(q, panel)
    runs = base / "actions/held/runs"
    manifests = base / "dispatch"
    manifests.mkdir(exist_ok=True)
    results = {}

    def fetch(case, name, cpu, order):
        key = case + "/" + name
        folder = runs / key
        if key not in results:
            if folder.exists() or check:
                outcome = response_work.readback(folder, design, key, GATE)
            else:
                # The request is durable before invoking the solver.
                save(manifests / f"{case}-{name}.json", order, False)
                outcome = response_work.run(folder, design, key, cpu, GATE)
            require(read(manifests / f"{case}-{name}.json") == order, "wrong owner")
            results[key] = {"case": case, "candidate_id": name, **outcome}
        return results[key]

    def schedule(case, cpu):
        def launch(name, mode, policy, before):
            return fetch(
                case, name, cpu, {"budget": mode, "policy": policy, "before": before}
            )

        events, requested = dispatch(plans[case], launch)
        save(
            manifests / (case + ".json"),
            {"events": events, "requests": list(requested)},
            check,
        )

    def complete(case, cpu):
        for name in ALL:
            fetch(case, name, cpu, {"policy": "oracle"})

    for stage in (schedule, complete):
        work = queue.Queue()
        for case in cases:
            work.put(case)

        def lane(cpu, work=work, stage=stage):
            finished = 0
            while True:
                try:
                    case = work.get_nowait()
                except queue.Empty:
                    break
                stage(case, cpu)
                finished += 1
                if finished % 4 == 0:
                    print(panel, stage.__name__, len(results), flush=True)

        with ThreadPoolExecutor(max_workers=len(cpus)) as pool:
            list(pool.map(lane, cpus))
        save(
            base / (stage.__name__ + ".json"),
            {
                "runs": len(results),
                "files": {
                    path.name: digest(path)
                    for path in manifests.glob("*.json")
                    if stage == complete or path.name in {f"{c}.json" for c in cases}
                },
            },
            check,
        )
    require(len(results) == 12 * len(cases), "incomplete panel")
    rows = [results[x] for x in sorted(results)]
    path = base / "actions/held.tsv"
    table(path, rows, check=check or path.exists())
    print(panel, "finished", digest(path), flush=True)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--cpus", default=str(min(os.sched_getaffinity(0))))
    cli.add_argument("--panels", choices=PANELS, nargs="+", default=PANELS)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    lanes = affinity(args.cpus)
    for p in args.panels:
        execute(args.archive.resolve(), p, lanes, args.check)
