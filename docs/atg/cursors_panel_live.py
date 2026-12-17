"""Hard dispatch from the measured bootstrap, charging each purchased alternative in full."""

import argparse
from pathlib import Path

import frontier_trials as ft
from alternatives_race_model import estimate
from bundles_clock_data import Physical, state
from construct_panel_donors import seal
from cursors_panel_native import MINIMUM, native
from cursors_panel_plan import ARMS, CASES, FINAL, LIVE_CAP, METHODS, SEED
from cursors_race_model import forecast, load, opening
from directed_oracle import native as load_graph
from directed_oracle import parse_tree
from frontier_actions import digest, read, require, table
from geo_actions import affinity
from memory_panel_runs import lanes
from reach_panel_runs import pin
from response_schedule import save
from response_schedule_lock import tariff
from survive_predict import read_rows


def remaining(rows, fee, reserve):
    return LIVE_CAP - fee - sum(r["work"] for r in rows) - reserve


def guard(room, quote):
    return max(quote, MINIMUM) <= room


def route(w, c, rows, models, bank, fee):
    initial, *starts = rows
    defer = bool(initial["unresolved"])
    allow = {a["arm"]: estimate(bank, a["arm"], a) for a in starts}
    ranking = [a["arm"] for a in sorted(starts, key=lambda x: (x["score"], x["arm"]))]
    choices = {m: [] for m in METHODS}
    labels = []
    if defer:
        choices = {m: ranking for m in METHODS}
        allow = {
            a: {"deadline_first": MINIMUM, "deadline_tail": 20_000_000} for a in ranking
        }
    elif len(starts) == 3 and all(r["complete"] for r in starts):
        g = Physical(ft.data(f"literal-{SEED}/{c}"))
        paid = {
            a["arm"]: {
                **state(a, g, []),
                "coordinate": a["coordinate"],
                "bootstrap": initial["work"],
            }
            for a in starts
        }
        expenses, labels, policy = forecast(models, bank, c, paid, initial["work"], fee)
        require(
            all(
                all(allow[r["arm"]][k] == r[k] for k in allow[r["arm"]])
                for r in expenses
            ),
            "cost drift",
        )
        choices = {
            r["method"]: r["continuation"].split(",")
            for r in policy
            if r["cap"] * 10**6 == LIVE_CAP
        }
        require(tuple(choices) == METHODS and choices["single"] == [ARMS[0]], "routing")
        labels = [r for r in labels if r["cap"] * 10**6 == LIVE_CAP]
    elif starts and starts[0]["complete"]:
        choices["single"] = [ARMS[0]]
    return {
        "case": c,
        "trigger": int(defer),
        "fee": fee,
        "starts": [r["receipt"] for r in rows],
        "quotes": allow,
        "labels": labels,
        "choices": choices,
    }


def founder(w, spec, off, models, bank, menu, fit, cpu, check):
    c = spec["case"]
    root = w / "panel/live" / c
    graph = load_graph(Path(spec["source"]))
    basis = graph.reference, parse_tree(graph, literal=True)[0]
    fee = tariff(menu + fit)
    cache = {}

    def buy(a, step, owner, limit, defer):
        commit = owner["commit"] if owner else spec["source_sha"]
        key = (a, step, commit, limit, defer)
        if key not in cache:
            folder = root / f"{len(cache):03d}-{a}-{step}"
            folder.mkdir(parents=True, exist_ok=True)
            save(
                folder / "request.json",
                {
                    "arm": a,
                    "step": step,
                    "owner": commit,
                    "limit": limit,
                    "defer": defer,
                },
                check,
            )
            cache[key] = native(
                w, folder, spec, basis, a, step, owner, limit, defer, off, cpu, check
            )
        return cache[key]

    initial = buy("initial", "initial", None, LIVE_CAP - fee, False)
    require(
        initial["score"] == int(spec["admission"])
        and initial["literal"] == spec["literal"],
        "bootstrap",
    )
    defer = bool(initial["unresolved"])
    reserve = FINAL if defer else 0
    quotes = (
        {a: MINIMUM for a in ARMS}
        if defer
        else opening(
            w,
            dict(
                spec,
                work=initial["work"],
                floor=initial["lower"] or "",
                admission=initial["score"],
            ),
        )
    )
    save(
        root / "opening.json",
        {"receipt": initial["receipt"], "quotes": quotes, "reserve": reserve},
        check,
    )
    rows = [initial]
    stopped = ""
    for a in ARMS:
        room = remaining(rows, fee, reserve)
        if not guard(room, quotes[a]):
            stopped = "guard/" + a + "/step0"
            break
        rows.append(buy(a, "step0", initial, room, defer))
        if not rows[-1]["complete"]:
            stopped = "partial/" + a + "/step0"
            break
    policy = route(w, c, rows, models, bank, fee)
    save(root / "choices.json", policy, check)
    outcomes = []
    usages = []
    for m in METHODS:
        single = m == "single" and not defer
        receipt = rows[:2] if single else rows.copy()
        stop = (
            "" if single and len(receipt) == 2 and receipt[1]["complete"] else stopped
        )
        keep = policy["choices"][m]
        for step, k in (("step2", "deadline_first"), ("tail4", "deadline_tail")):
            for a in keep:
                if stop:
                    break
                room = remaining(receipt, fee, reserve)
                if not guard(room, policy["quotes"][a][k]):
                    stop = f"guard/{a}/{step}"
                    break
                owner = next(r for r in reversed(receipt) if r["arm"] == a)
                receipt.append(buy(a, step, owner, room, defer))
                if not receipt[-1]["complete"]:
                    stop = f"partial/{a}/{step}"
        if defer:
            best = min(receipt, key=lambda r: r["score"])
            require(remaining(receipt, fee, 0) >= FINAL, "lost terminal funding")
            receipt.append(buy(best["arm"], "terminal", best, FINAL, False))
        used = fee
        for i, r in enumerate(receipt):
            step, a = r["step"], r["arm"]
            if step == "step0":
                forecast_cost = quotes[a]
            elif step in ("step2", "tail4"):
                forecast_cost = policy["quotes"][a][
                    "deadline_first" if step == "step2" else "deadline_tail"
                ]
            else:
                forecast_cost = FINAL if step == "terminal" else 0
            limit = (
                FINAL if step == "terminal" else LIVE_CAP - used - (reserve if i else 0)
            )
            require(
                r["work"] <= r["limit"] == limit and forecast_cost <= limit,
                "incorrect lease",
            )
            usages.append(
                {
                    "case": c,
                    "method": m,
                    "index": i,
                    "arm": a,
                    "step": step,
                    "before": used,
                    "estimate": forecast_cost,
                    "limit": limit,
                    "folder": r["folder"],
                    "bill": r["work"],
                    "after": used + r["work"],
                }
            )
            used += r["work"]
        best = min(receipt, key=lambda r: r["score"])
        proof = max(receipt, key=lambda r: r["lower"])
        require(
            used <= LIVE_CAP and proof["lower"] <= best["score"], "expense or endpoint"
        )
        outcomes.append(
            {
                "case": c,
                "method": m,
                "defer": int(defer),
                "continuation": ",".join(keep),
                "stop": stop,
                "menu_ns": menu,
                "fit_ns": fit,
                "fee": fee,
                "calls": len(receipt),
                "used": used,
                "room": LIVE_CAP - used,
                "start": initial["score"],
                "initial_lower": initial["lower"],
                "score": best["score"],
                "witness": best["witness"],
                "owner": best["arm"],
                "lower": proof["lower"],
                "proof": proof["proof"],
                "proof_owner": proof["arm"] if proof["proof"] else "",
                **{
                    k: sum(r[k] for r in receipt)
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
            }
        )
    print(c, len(cache), flush=True)
    return list(cache.values()), usages, outcomes


def run(w, cpus, check):
    root = w / "panel/live"
    root.mkdir(exist_ok=True)
    files = [
        w / f
        for f in (
            "panel/registration.json",
            "paired/lock.json",
            "race/opening.json",
            "race/lock.json",
        )
    ]
    for f in files:
        pin(f)
    files.extend(
        [
            Path(__file__),
            Path(__file__).with_name("cursors_panel_native.py"),
            w / "race/cost.json",
            w / "release/budget/bin/larch3",
            w / "release/budget/share/larch3/larch3_joint_replay.py",
        ]
    )
    seal(root / "lock.json", files, check)
    menu = {r["case"]: int(r["process_ns"]) for r in read_rows(w / "paired/cost.tsv")}
    fit = round(read(w / "race/cost.json")["cpu_s"] * 1e9 / len(CASES))
    offers = {(r["case"], r["method"]): r for r in read_rows(w / "paired/offers.tsv")}
    specs = read_rows(w / "panel/roster.tsv")
    require(list(CASES) == [s["case"] for s in specs], "population")
    models, bank = load(w)
    rows = lanes(
        specs,
        cpus,
        lambda s, cpu: founder(
            w, s, offers, models, bank, menu[s["case"]], fit, cpu, check
        ),
    )
    outputs = []
    for i, tag in enumerate(("calls", "usages", "results")):
        path = root / (tag + ".tsv")
        table(
            path, [r for batch in rows for r in batch[i]], check=check or path.exists()
        )
        outputs.append(path)
    seal(
        root / "summary.json",
        [
            root / "lock.json",
            *outputs,
            *(root / c / s for c in CASES for s in ("choices.json", "opening.json")),
        ],
        check,
    )
    print("live", digest(root / "summary.json"))


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("q", type=Path)
    p.add_argument("--check", action="store_true")
    p.add_argument("--cpus", default="0,1,2,3")
    args = p.parse_args()
    run(args.q.resolve(), affinity(args.cpus), args.check)
