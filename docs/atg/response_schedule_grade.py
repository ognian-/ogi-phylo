"""Reconcile prospective decisions and compare policies within founder.

The audit reads the archived resource meters rather than rerunning timers.
Use response_schedule.py --check before this command to reconstruct every
branch from its native invocation and independent replay.
"""

import argparse
from itertools import combinations
from pathlib import Path

import numpy as np

from frontier_actions import digest, read, require, table
from response_schedule import PANELS, validate
from response_schedule_lock import (
    ALL,
    BUDGET,
    CASES,
    CONTROLS,
    EXTRA,
    GATE,
    read_rows,
    tariff,
)


def bill(row, mode):
    native = int(row["work"])
    require(0 < native <= GATE, "reservation overrun")
    return native + (
        tariff(round(float(row["check_cpu"]) * 1e9))
        if mode in ("joint", "uncapped")
        else 0
    )


def reconcile(forecast, slate, stream):
    """Check all launches, stops and charges with an independent loop."""
    observed = {}
    owners = {}
    for e in stream["events"]:
        key = e["policy"], e["budget"]
        require(key[0] in CONTROLS and key[1] in BUDGET, "unexpected policy")
        owners.setdefault(
            e["name"], {field: e[field] for field in ("policy", "budget", "before")}
        )
        observed.setdefault(key, []).append(e)
    require(list(owners) == stream["requests"], "missing or surplus execution")
    for p in CONTROLS:
        for mode, (ceiling, gate) in BUDGET.items():
            queue = forecast["queue"][p]
            cost = tariff(forecast["forecast_ns"][p])
            requests = observed[p, mode]
            require(1 <= len(requests) <= len(queue), "missing action")
            for i, e in enumerate(requests):
                require(
                    i == e["index"]
                    and e["name"] == queue[i]
                    and cost == e["before"]
                    and cost + gate <= ceiling,
                    "invalid admission",
                )
                payment = bill(slate[e["name"]], mode)
                cost += payment
                require(
                    e["bill"] == payment and cost == e["after"] <= ceiling,
                    "unpaid work",
                )
            require(len(requests) == len(queue) or cost + gate > ceiling, "early stop")
    return owners, observed


def summary(panel, forecast, slate, mode, policy, actions):
    scores = [int(slate[a]["score"]) for a in actions]
    target = min(int(r["score"]) for r in slate.values())
    chosen = actions[scores.index(min(scores))]
    cpu = forecast["forecast_ns"][policy]
    work = sum(int(slate[a]["work"]) for a in actions)
    paid = tariff(cpu) + sum(bill(slate[a], mode) for a in actions)
    floors = [int(slate[a]["floor"]) for a in actions if slate[a]["floor"]]
    return {
        "panel": panel,
        "budget": mode,
        "policy": policy,
        "case": forecast["case"],
        "n": len(actions),
        "selected": chosen,
        "score": min(scores),
        "oracle": target,
        "loss": min(scores) - target,
        "native": work,
        "external_ns": sum(round(float(slate[a]["check_cpu"]) * 1e9) for a in actions),
        "solve_ns": sum(round(float(slate[a]["solve_cpu"]) * 1e9) for a in actions),
        "forecast_ns": cpu,
        "charged": paid,
        "floor": max(floors, default=""),
        "admitted": ",".join(actions),
    }


def panel(root, name, forecasts):
    base = root / "schedule" / name
    require(validate(root) == read(base / "start.json"), "changed launch")
    cases = CASES if name == "oracle" else EXTRA
    for part in ("schedule", "complete"):
        m = read(base / f"{part}.json")
        for path, sha in m["files"].items():
            require(digest(base / "dispatch" / path) == sha, "changed dispatch")
    data = read_rows(base / "actions/held.tsv")
    trials = {(r["case"], r["candidate_id"]): r for r in data}
    require(len(data) == len(trials) == 12 * len(cases), "incomplete panel")
    outcome = []
    grouped = []
    count = 0
    for case in cases:
        forecast = forecasts[case]
        slate = {a: trials[case, a] for a in ALL}
        require(
            len({r["prefix_sha"] for r in slate.values()}) == 1, "mismatched branches"
        )
        owners, observed = reconcile(
            forecast, slate, read(base / "dispatch" / (case + ".json"))
        )
        count += len(owners)
        for a in ALL:
            require(
                read(base / "dispatch" / f"{case}-{a}.json")
                == owners.get(a, {"policy": "oracle"}),
                "wrong first request",
            )
        for p in CONTROLS:
            for mode in BUDGET:
                actions = [e["name"] for e in observed[p, mode]]
                outcome.append(summary(name, forecast, slate, mode, p, actions))
            # Descriptive unbounded control. No admission credit for an
            # oracle completion that occurred after policy execution.
            outcome.append(
                summary(name, forecast, slate, "uncapped", p, forecast["queue"][p])
            )
        for p, codes in forecast["codes"].items():
            ties = [(a, b) for a, b in combinations(ALL, 2) if codes[a] == codes[b]]

            def count_diff(column, ties=ties, slate=slate):
                return sum(slate[a][column] != slate[b][column] for a, b in ties)

            grouped.append(
                {
                    "panel": name,
                    "case": case,
                    "group": p,
                    "ties": len(ties),
                    **{
                        k: count_diff(k)
                        for k in (
                            "arrival",
                            "arrival_sha",
                            "search1",
                            "score",
                            "output_sha",
                            "work",
                            "floor",
                        )
                    },
                }
            )
    require(
        count == read(base / "schedule.json")["runs"]
        and len(data) == read(base / "complete.json")["runs"],
        "coalescing",
    )
    return outcome, grouped


def total(rows):
    def values(k):
        return np.array([r[k] for r in rows], dtype=np.int64)

    misses = values("loss") > 0
    fields = (
        "n",
        "score",
        "oracle",
        "loss",
        "charged",
        "native",
        "forecast_ns",
        "solve_ns",
        "external_ns",
    )
    return {
        **{k: values(k).sum() for k in fields},
        "missed": int(misses.sum()),
        "cpu_s": round(sum(int(values(k).sum()) for k in fields[-3:]) / 1e9, 6),
        "max_charge": values("charged").max(),
        "no_floor": sum(r["floor"] == "" for r in rows),
    }


def contrast(rows, control):
    require([r["case"] for r in rows] == [r["case"] for r in control], "unpaired")
    gain = np.array(
        [b["score"] - r["score"] for r, b in zip(rows, control, strict=True)]
    )
    boot = np.random.default_rng(839196).choice(gain, (5000, len(gain))).sum(axis=1)
    lo, hi = np.quantile(boot, [0.025, 0.975])
    return {
        "saved": gain.sum(),
        "wins": int(sum(gain > 0)),
        "losses": int(sum(gain < 0)),
        "lo": round(float(lo), 3),
        "hi": round(float(hi), 3),
    }


def analyze(root, panels, check):
    path = root / "schedule"
    forecasts = {r["case"]: r for r in read(path / "forecast.json")}
    for name in panels:
        rows, groups = panel(root, name, forecasts)
        summary = []
        for mode in (*BUDGET, "uncapped"):
            controls = {
                p: [r for r in rows if r["budget"] == mode and r["policy"] == p]
                for p in CONTROLS
            }
            for p, items in controls.items():
                summary.append(
                    {
                        "panel": name,
                        "budget": mode,
                        "policy": p,
                        **total(items),
                        **contrast(items, controls["full"]),
                    }
                )
        for file, data in (("costs", rows), ("summary", summary), ("groups", groups)):
            table(path / name / (file + ".tsv"), data, check=check)
        for line in summary:
            if line["budget"] == "joint":
                print(line, flush=True)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--panels", choices=PANELS, nargs="+", default=PANELS)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    analyze(args.archive.resolve(), args.panels, args.check)
