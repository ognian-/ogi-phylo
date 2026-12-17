"""Reproduce the previous matched early5 response trajectories; join only fresh prefixes."""

import argparse
import time
from collections import defaultdict
from pathlib import Path

import frontier_trials as ft
from foundry_time_data import Physical
from frontier_actions import digest, read, require, write
from phase_tie_repair import snapshot
from survive_predict import read_rows

OLD = "atg-foundry.uqqJNBeF"
ARMS = ("none", "compensation", "natural", "shared")
CAPS = (64, 128, 256, 512)
METHODS = ("price", "random", "dmd", "verified", "spectral")


def state(row, g, files):
    path = Path(row["folder"]) / "run"
    f = path / "search-000000/witness.pb"
    status = path / "RESULT.json"
    files.extend([f, status])
    shape, _, cost = snapshot(f)
    require(cost == int(row["score"]) == g.price(shape), "unmatched witness")
    summary = read(status)["grammar"]
    require(
        cost == summary["total"] and summary["snapshot"] == "search-000000",
        "pair commitment",
    )
    groups, blocks = g.state(shape)
    moves = g.swaps(shape)
    record = {
        "case": row["case"],
        "arm": row["arm"],
        **{
            k: int(row[k])
            for k in (
                "start",
                "arrival",
                "score",
                "j1",
                "j2",
                "paths",
                "paid",
                "work",
                "proof_work",
                "verify_work",
                "producer_work",
                "chart_work",
            )
        },
    }
    require(record["j1"] + record["j2"] == record["arrival"] - cost, "pair gains")
    return {
        **record,
        "nodes": summary["nodes"],
        "edges": summary["edges"],
        "groups": len(groups),
        "strict": len(moves),
        "max_gain": max(moves.values(), default=0),
        "sum_gain": sum(moves.values()),
        "blocks": blocks.tolist(),
    }


def original(r):
    root = r.parent / OLD / "panel"
    files = []

    def rows(k):
        p = root / f"{k}.tsv"
        files.append(p)
        return read_rows(p)

    selected = {
        (r["case"], r["actual"]) for r in rows("guided-map") if r["arm"] != "adaptive"
    }
    selected.update((r["case"], "path-first") for r in rows("roster"))
    require(len(selected) == 306, "distinct matched histories")
    calls = {
        Path(r["folder"]): r
        for tag in ("controls-calls", "guided-calls")
        for r in rows(tag)
    }
    measures = {(s["case"], s["arm"], s["segment"]): s for s in rows("segments")}
    jobs = defaultdict(list)
    for x in rows("jobs"):
        jobs[x["case"], x["arm"], x["segment"]].append(x)
    checks = defaultdict(list)
    for x in rows("checkpoints"):
        if x["reason"] == "search":
            checks[x["case"], x["arm"], x["segment"]].append(x)
    data = []
    last = None
    for case, arm in sorted(selected):
        if case != last:
            g = Physical(ft.data(f"literal-7719320/{case}"))
            last = case
        first = measures[case, arm, "step0"]
        pair = jobs[case, arm, "step0"]

        def count(rows, kind):
            return sum(j["kind"] == kind for j in rows)

        base = state(
            {
                **first,
                "start": first["before"],
                "arrival": first["admission"],
                "j1": pair[0]["gain"],
                "j2": pair[1]["gain"],
                "paths": count(pair, "paths"),
                "paid": count(pair, "paid"),
            },
            g,
            files,
        )
        activity = []
        work = []
        cpu = []
        wall = []
        prices = []
        running = 0
        for stage in ("step0", "step2", "tail4"):
            key = case, arm, stage
            info = measures[key]
            call = calls[Path(info["folder"])]
            require(
                call["receipt"] == info["receipt"]
                and call["after"] == "0"
                and call["cap"] == "5000000",
                "arm clocks",
            )
            events = jobs[key]
            for i, publication in enumerate(checks[key]):
                block = events[2 * i : 2 * i + 2]
                require(len(block) == 2, "pair")
                activity.append(
                    [
                        sum(int(k["gain"]) for k in block),
                        count(block, "paths"),
                        count(block, "paid"),
                    ]
                )
                if stage != "step0":
                    prices.append(int(publication["price"]))
                    work.append(running + int(publication["work"]))
            if stage != "step0":
                running += int(info["work"])
                cpu.append(float(call["solve_cpu"]) + float(call["check_cpu"]))
                wall.append(
                    (int(call["solve_wall_ns"]) + int(call["check_wall_ns"])) / 1e9
                )
        require(
            len(work) == 3 and running == work[-1] and len(activity) == 4,
            "historical trajectory",
        )
        data.append(
            {
                **base,
                "labels": {
                    "work": work,
                    "gain": [base["score"] - v for v in prices],
                    "history": activity,
                    "cpu": [cpu[0], sum(cpu)],
                    "wall": [wall[0], sum(wall)],
                },
            }
        )
    return data, files


def fresh(r):
    files = [
        r / "panel/prefix.tsv",
        r / "panel/roster.tsv",
        r / "panel/plan.json",
        r / "clock/plan.json",
    ]
    specs = {x["case"]: x for x in read_rows(files[1])}
    rows = read_rows(files[0])
    require(
        len(specs) == 64
        and len(rows) == 256
        and {(a["case"], a["arm"]) for a in rows}
        == {(c, t) for c in specs for t in ARMS},
        "fresh arms",
    )
    data = []
    last = None
    for row in rows:
        c = row["case"]
        if c != last:
            g = Physical(ft.data(f"literal-7719321/{c}"))
            last = c
        require(
            int(specs[c]["admission"]) == int(row["start"])
            and row["after"] == "0"
            and row["cap"] == "5000000"
            and int(row["count"]) == 2,
            "prefix contract",
        )
        data.append({**state(row, g, files), "bootstrap": int(specs[c]["work"])})
    return data, files


def main(r, check):
    tic = time.process_time()
    root = r / "clock"
    data, files = original(r)
    files.extend(
        [
            Path(__file__).resolve(),
            *[
                Path(__file__).with_name(k + ".py").resolve()
                for k in (
                    "foundry_time_data",
                    "phase_tie_repair",
                    "frontier_trials",
                    "active_temporal_compact",
                )
            ],
        ]
    )
    pins = {str(p): digest(p) for p in set(files)}
    for name, value in [("prior", data), ("prior-inputs", pins)]:
        path = root / f"{name}.json"
        if check:
            require(read(path) == value, "prior drift")
        else:
            write(path, value)
    if not check:
        write(root / "prior-cost.json", {"cpu_s": time.process_time() - tic})
    print(len(data), time.process_time() - tic)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("r", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    main(args.r.resolve(), args.check)
