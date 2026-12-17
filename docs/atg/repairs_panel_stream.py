"""Pay the sealed continuation calendar, respecting the remaining online lease."""

import argparse
from collections import defaultdict
from pathlib import Path

from construct_panel_donors import seal
from cursors_panel_native import MINIMUM
from frontier_actions import digest, read, require, table
from geo_actions import affinity
from reach_panel_runs import pin
from repairs_panel_final import Purchases
from repairs_panel_plan import (
    BOOT,
    CAP,
    CASES,
    CHAMPION,
    FINAL,
    METHODS,
    MODES,
    PREDICT_NS,
)
from response_schedule import save
from survive_predict import read_rows
from turns_panel_native import workers
from turns_panel_stream import calendar
from turns_panel_stream import scope as amount


def schedule(mode, trigger, retry, limit, step, entry, quote):
    if trigger or mode == "full" or (mode in ("defer", "combined") and retry):
        return 1, 1, 1
    rule = "sized" if mode in ("sized", "combined") else "clamp"
    return amount(limit, step, rule, False, entry, quote)


def policy(buyer, opened, decision, fees, expenses, mode, primary):
    initial = opened["initial"]
    starts, keep, stop = calendar(opened, decision)
    case = decision["case"]
    m = decision["method"] if primary else mode
    trigger = bool(initial["unresolved"])
    fee = int(fees["fee"])
    reserve = opened["reserve"]
    require(fee == opened["fee"] and reserve == int(trigger) * FINAL, "fee or reserve")
    prefix = {r["arm"]: r for r in starts}
    latest = prefix.copy()
    rows = [initial, *starts]
    veto = ""
    retry = any(r["deferred"] for r in starts) and not trigger

    def room():
        return CAP - fee - reserve - sum(r["work"] for r in rows)

    for step, k in (("step2", "deadline_first"), ("tail4", "deadline_tail")):
        for a in keep:
            if stop:
                break
            limit = room()
            quote = int(expenses[a][k])
            if limit < MINIMUM:
                stop = f"minimum/{a}/{step}"
                break
            if limit < quote and not trigger:
                if not veto:
                    veto = f"{a}/{step}"
                if mode == "guard" or not max(r["lower"] for r in rows):
                    stop = f"guard/{a}/{step}"
                    break
                retry = True
            purse = schedule(mode, trigger, retry, limit, step, prefix[a], quote)
            row = buyer.buy(a, step, latest[a], limit, purse)
            latest[a] = row
            rows.append(row)
            if not row["complete"]:
                stop = f"partial/{a}/{step}"
    winner = min(rows, key=lambda x: x["score"])
    deferred = trigger or any(r["deferred"] for r in rows)
    if deferred and (trigger or room() >= FINAL):
        terminal = buyer.terminal(winner, FINAL)
        require(terminal["score"] == winner["score"], "proof call changed price")
        rows.append(terminal)
    proof = max(rows, key=lambda x: x["lower"])
    used = fee
    usage = []
    for i, r in enumerate(rows):
        a, s = r["arm"], r["step"]
        amount = BOOT if not i else FINAL if s == "terminal" else CAP - used - reserve
        estimate = (
            0
            if not i
            else expenses[a]["opening"]
            if s == "step0"
            else amount
            if s == "terminal"
            else expenses[a]["deadline_first" if s == "step2" else "deadline_tail"]
        )
        require(
            r["work"] <= r["limit"] == amount and used + amount <= CAP,
            "unaffordable purchase",
        )
        usage.append(
            {
                "case": case,
                "method": m,
                "index": i,
                "arm": a,
                "step": s,
                "before": used,
                "estimate": int(estimate),
                "limit": amount,
                "folder": r["folder"],
                "bill": r["work"],
                "after": used + r["work"],
            }
        )
        used += r["work"]
    require(
        0 <= proof["lower"] <= winner["score"] and used <= CAP, "endpoints or limit"
    )
    result = {
        "case": case,
        "method": m,
        "defer": int(trigger),
        "continuation": ",".join(keep),
        "stop": stop,
        "menu_ns": fees["menu_ns"],
        "fit_ns": fees["fit_ns"],
        "fee": fee,
        "calls": len(rows),
        "used": used,
        "room": CAP - used,
        "start": initial["score"],
        "initial_lower": initial["lower"],
        "score": winner["score"],
        "witness": winner["witness"],
        "owner": winner["arm"],
        "lower": proof["lower"],
        "proof": proof["proof"],
        "proof_owner": proof["arm"] if proof["proof"] else "",
        **{
            k: sum(r[k] for r in rows)
            for k in (
                "jobs",
                "proof_work",
                "verify_work",
                "producer_work",
                "coordinate",
                "solve_cpu",
                "check_cpu",
                "attempts",
                "verified",
            )
        },
        "veto": veto,
        "retry": int(retry),
        "terminal": int(rows[-1]["step"] == "terminal"),
    }
    return usage, result


def founder(d, spec, fees, decisions, expenses, primary, cpu, check):
    c = spec["case"]
    buyer = Purchases(d, spec, {}, cpu, check, "continuations" if primary else "sizing")
    live = d / "panel/live" / c
    opened = read(live / "opening.json")
    roots = [opened["initial"], *opened["records"]]
    require(
        tuple(r["method"] for r in decisions[: len(METHODS)]) == METHODS,
        "missing methods",
    )
    if not primary:
        for row in read(live / "paid.json"):
            p = read(Path(row["folder"]) / "request.json")
            buyer.cache[
                p["arm"], p["step"], p["owner"], p["limit"], tuple(p["purse"])
            ] = row
    selected = (
        [(r, "combined") for r in decisions]
        if primary
        else [(next(r for r in decisions if r["method"] == CHAMPION), m) for m in MODES]
    )
    save(
        live / ("orders.json" if primary else "control-orders.json"),
        {
            "orders": [{"decision": r, "mode": m} for r, m in selected],
            "quotes": expenses,
        },
        check,
    )
    records = [
        policy(buyer, opened, r, fees, expenses, mode, primary) for r, mode in selected
    ]
    charged = {item["folder"] for usage, _ in records for item in usage}
    if primary:
        save(live / "paid.json", list(buyer.cache.values()), check)
    calls = [r for r in roots + list(buyer.cache.values()) if r["folder"] in charged]
    require(len(calls) == len(charged), "extra acquisition")
    print(c, len(calls), flush=True)
    return calls, [x for usage, _ in records for x in usage], [r for _, r in records]


def run(d, cpus, primary, check):
    root = d / "panel"
    target = root / ("live" if primary else "control")
    target.mkdir(exist_ok=True)
    locks = [
        d / "race/lock.json",
        root / "prefix.json",
        root / "fees.json",
        root / "opening-start.json",
    ]
    if not primary:
        locks.append(root / "live/summary.json")
    for p in locks:
        pin(p)
    seal(
        target / "lock.json",
        [
            *locks,
            Path(__file__),
            *(
                Path(__file__).with_name(k + ".py")
                for k in (
                    "turns_panel_native",
                    "turns_panel_stream",
                    "cursors_panel_native",
                    "repairs_panel_native",
                    "repairs_panel_final",
                )
            ),
        ],
        check,
    )
    specs = read_rows(root / "roster.tsv")
    require([r["case"] for r in specs] == list(CASES), "roster")
    fees = {r["case"]: r for r in read_rows(root / "fees.tsv")}
    expenses = defaultdict(dict)
    for r in read_rows(d / "race/entries.tsv") + read_rows(d / "race/expenses.tsv"):
        expenses[r["case"]].setdefault(r["arm"], {}).update(r)
    decisions = defaultdict(list)
    for r in read_rows(d / "race/decisions.tsv"):
        require(int(r["cap"]) * 1_000_000 == CAP, "cap mismatch")
        decisions[r["case"]].append(r)
    print(
        "prediction",
        read(d / "race/cost.json")["cpu_s"],
        "allowance",
        PREDICT_NS / 1e9,
        flush=True,
    )
    data = workers(
        specs,
        cpus,
        lambda s, cpu: founder(
            d,
            s,
            fees[s["case"]],
            decisions[s["case"]],
            expenses[s["case"]],
            primary,
            cpu,
            check,
        ),
    )
    outputs = []
    for i, name in enumerate(("calls", "usages", "results")):
        path = target / (name + ".tsv")
        rows = [r for batch in data for r in batch[i]]
        if not check and not path.exists():
            tmp = path.with_suffix(".tmp")
            table(tmp, rows)
            tmp.replace(path)
        table(path, rows, check=True)
        outputs.append(path)
        print(name, len(rows), digest(path))
    extras = ("orders.json", "paid.json") if primary else ("control-orders.json",)
    seal(
        target / "summary.json",
        [
            target / "lock.json",
            *outputs,
            *(root / "live" / c / s for c in CASES for s in extras),
        ],
        check,
    )


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("q", type=Path)
    p.add_argument("stage", choices=["live", "control"])
    p.add_argument("--check", action="store_true")
    p.add_argument("--cpus", default="0,1,2,3")
    args = p.parse_args()
    run(args.q.resolve(), affinity(args.cpus), args.stage == "live", args.check)
