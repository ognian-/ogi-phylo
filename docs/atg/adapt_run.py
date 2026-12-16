"""Pay each decision from its own ledger, then complete the blinded menus."""

import argparse
import queue
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from time import thread_time_ns

import response_work
from adapt_fresh import CASES, MIXED
from adapt_policy import ALL, CAP, MARGIN, POLICIES, RESERVE, select, tariff
from frontier_actions import digest, read, require, table
from geo_actions import affinity
from response_schedule import panel_plan, save

PANELS = ("producer", "oracle")


def dispatch(f, mixed, fetch, audit=None):
    """A shared execution cache may satisfy a request only after policy admission."""
    stop_ns, results, events = {}, {}, []
    for p in POLICIES:
        observed = {}
        spent = tariff(f["forecast_ns"][p])
        stop_ns[p] = 0
        while True:
            start = thread_time_ns()
            action, insurance = select(f, p, observed, mixed)
            ns = thread_time_ns() - start
            if audit is not None:
                rows = audit["events"]
                ns = (
                    rows[len(events)]["think_ns"]
                    if len(events) < len(rows) and rows[len(events)]["policy"] == p
                    else audit["stop_ns"][p]
                )
            require(type(ns) is int and 0 <= tariff(ns) <= MARGIN, "unfunded decision")
            spent += tariff(ns)
            if action is None or spent + RESERVE + MARGIN > CAP:
                stop_ns[p] = ns
                break
            require(action in ALL and action not in observed, "duplicate")
            if action not in results:
                results[action] = fetch(
                    action, {"policy": p, "budget": "joint", "before": spent}
                )
            r = observed[action] = results[action]
            bill = r["work"] + tariff(round(r["check_cpu"] * 1e9))
            require(
                0 < r["work"] <= response_work.CAP
                and 0 <= r["check_cpu"] <= 8
                and bill <= RESERVE,
                "branch reservation exceeded",
            )
            events.append(
                {
                    "policy": p,
                    "budget": "joint",
                    "before": spent,
                    "bill": bill,
                    "after": spent + bill,
                    "name": action,
                    "index": len(observed) - 1,
                    "think_ns": ns,
                    "insurance": insurance,
                }
            )
            spent += bill
            if insurance:
                break
        require(observed and spent <= CAP, "invalid schedule")
    return {"events": events, "requests": list(results), "stop_ns": stop_ns}


def validate(q, plan):
    spec = read(q / "schedule/freeze.json")
    for path, code in {**spec["inputs"], **plan["pins"]}.items():
        require(digest(Path(path)) == code, "changed input " + path)
    for k, v in spec["source"].items():
        require(digest(Path(__file__).with_name(k + ".py")) == v, "changed policy code")
    return {
        str(p): digest(p)
        for p in (
            q / "schedule/freeze.json",
            q / "spectrum/freeze.json",
            Path(__file__).resolve(),
            Path(response_work.__file__),
            Path(__file__).with_name("response_schedule.py").resolve(),
        )
    }


def execute(q, panel, cpus, check):
    mixed = panel == "producer"
    cases = MIXED if mixed else CASES
    base = q / "schedule" / panel
    manifests = base / "dispatch"
    manifests.mkdir(parents=True, exist_ok=True)
    plan = panel_plan(q, panel)
    save(base / "start.json", validate(q, plan), check)
    forecasts = {f["case"]: f for f in read(q / "schedule/forecast.json")}
    runs = base / "actions/held/runs"
    results = {}

    def fetch(case, action, cpu, request):
        key = case + "/" + action
        if key not in results:
            f = manifests / f"{case}-{action}.json"
            folder = runs / key
            save(f, request, check or folder.exists())
            row = (
                response_work.readback(folder, plan, key)
                if check or folder.exists()
                else response_work.run(folder, plan, key, cpu)
            )
            results[key] = {"case": case, "candidate_id": action, **row}
        return results[key]

    def schedule(case, cpu):
        path = manifests / (case + ".json")
        recorded = read(path) if path.exists() or check else None
        row = dispatch(
            forecasts[case], mixed, lambda a, r: fetch(case, a, cpu, r), recorded
        )
        save(path, row, check)

    def complete(case, cpu):
        for a in ALL:
            fetch(case, a, cpu, {"policy": "oracle"})

    for stage in (schedule, complete):
        work = queue.Queue()
        for case in cases:
            work.put(case)

        def lane(cpu, work=work, stage=stage):
            while True:
                try:
                    case = work.get_nowait()
                except queue.Empty:
                    break
                stage(case, cpu)
                print(panel, stage.__name__, case, len(results), flush=True)

        with ThreadPoolExecutor(max_workers=len(cpus)) as pool:
            list(pool.map(lane, cpus))
        save(
            base / (stage.__name__ + ".json"),
            {
                "runs": len(results),
                "files": {
                    f.name: digest(f)
                    for f in manifests.glob("*.json")
                    if stage == complete or f.stem in cases
                },
            },
            check,
        )
    require(len(results) == 12 * len(cases), "incomplete panel")
    path = base / "actions/held.tsv"
    table(path, [results[k] for k in sorted(results)], check=check or path.exists())
    print(panel, "finished", digest(path), flush=True)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--cpus", required=True)
    cli.add_argument("--panels", choices=PANELS, nargs="+", default=PANELS)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    for panel in args.panels:
        execute(args.archive.resolve(), panel, affinity(args.cpus), args.check)
