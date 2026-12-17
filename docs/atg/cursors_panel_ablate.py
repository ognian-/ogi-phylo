"""Measure the no-deferral control on exactly the unresolved live bootstraps."""

import argparse
from pathlib import Path

from construct_panel_donors import seal
from cursors_panel_live import guard, remaining, route
from cursors_panel_native import native
from cursors_panel_plan import ARMS, CASES, FINAL, LIVE_CAP
from cursors_race_model import load, opening
from directed_oracle import native as load_graph
from directed_oracle import parse_tree
from frontier_actions import read, require, table
from geo_actions import affinity
from memory_panel_runs import lanes
from reach_panel_runs import pin
from response_schedule import save
from response_schedule_lock import tariff
from survive_predict import read_rows


def control(w, root, spec, off, models, bank, fee, cpu, check):
    c = spec["case"]
    graph = load_graph(Path(spec["source"]))
    basis = graph.reference, parse_tree(graph, literal=True)[0]
    initial = native(
        w,
        w / "panel/live" / c / "000-initial-initial",
        spec,
        basis,
        "initial",
        "initial",
        None,
        LIVE_CAP - fee,
        False,
        off,
        cpu,
        True,
    )
    require(initial["unresolved"] and not initial["lower"], "wrong treatment")
    base = root / c
    base.mkdir(exist_ok=True)
    quotes = opening(
        w, dict(spec, work=initial["work"], floor="", admission=initial["score"])
    )
    save(
        base / "opening.json",
        {"fee": fee, "quotes": quotes, "receipt": initial["receipt"]},
        check,
    )
    rows = [initial]
    stop = ""

    def issue(a, step, owner, limit):
        folder = base / f"{len(rows):03d}-{a}-{step}"
        folder.mkdir(exist_ok=True)
        save(folder / "request.json", {"owner": owner["commit"], "limit": limit}, check)
        r = native(
            w, folder, spec, basis, a, step, owner, limit, False, off, cpu, check
        )
        rows.append(r)
        require(remaining(rows, fee, 0) >= 0, "cap breach")
        return r["complete"]

    for a in ARMS:
        room = remaining(rows, fee, 0)
        if not guard(room, quotes[a]):
            stop = "guard/" + a + "/step0"
            break
        if not issue(a, "step0", initial, room):
            stop = "partial/" + a + "/step0"
            break
    if not stop:
        plan = route(w, c, [dict(initial, unresolved=0), *rows[1:]], models, bank, fee)
        save(base / "choices.json", plan, check)
        for step, k in (("step2", "deadline_first"), ("tail4", "deadline_tail")):
            for a in plan["choices"]["linear"]:
                if stop:
                    break
                room = remaining(rows, fee, 0)
                if not guard(room, plan["quotes"][a][k]):
                    stop = f"guard/{a}/{step}"
                else:
                    owner = next(r for r in reversed(rows) if r["arm"] == a)
                    if not issue(a, step, owner, room):
                        stop = f"partial/{a}/{step}"
    winner = min(rows, key=lambda r: r["score"])
    evidence = max(rows, key=lambda r: r["lower"])
    out = {
        "case": c,
        "stop": stop,
        "score": winner["score"],
        "witness": winner["witness"],
        "lower": evidence["lower"],
        "proof": evidence["proof"],
        "fee": fee,
        "jobs": sum(r["jobs"] for r in rows),
        "verify_work": sum(r["verify_work"] for r in rows),
        "used": LIVE_CAP - remaining(rows, fee, 0),
    }
    # Optional secondary cut isolates the terminal receipt from the preceding jobs.
    if remaining(rows, fee, 0) >= FINAL:
        issue(winner["arm"], "terminal", winner, FINAL)
    evidence = max(rows, key=lambda r: r["lower"])
    out.update(
        extra_used=LIVE_CAP - remaining(rows, fee, 0),
        extra_lower=evidence["lower"],
        extra_proof=evidence["proof"],
    )
    return rows, out


def run(w, cpus, check):
    root = w / "panel/ablation"
    root.mkdir(exist_ok=True)
    lock = w / "panel/live/summary.json"
    pin(lock)
    seal(root / "lock.json", [lock, Path(__file__)], check)
    failures = {
        r["case"]
        for r in read_rows(w / "panel/live/calls.tsv")
        if r["step"] == "initial" and int(r["unresolved"])
    }
    fit = round(read(w / "race/cost.json")["cpu_s"] * 1e9 / len(CASES))
    fees = {
        r["case"]: tariff(int(r["process_ns"]) + fit)
        for r in read_rows(w / "paired/cost.tsv")
    }
    specs = [s for s in read_rows(w / "panel/roster.tsv") if s["case"] in failures]
    offers = {(r["case"], r["method"]): r for r in read_rows(w / "paired/offers.tsv")}
    models, bank = load(w)
    result = lanes(
        specs,
        cpus,
        lambda s, cpu: control(
            w, root, s, offers, models, bank, fees[s["case"]], cpu, check
        ),
    )
    outputs = []
    for name, data in (
        ("calls", [r for rows, _ in result for r in rows]),
        ("control", [r for _, r in result]),
    ):
        path = root / (name + ".tsv")
        table(path, data, check=check or path.exists())
        outputs.append(path)
    seal(root / "summary.json", [root / "lock.json", *outputs], check)
    print("reserve-only control", len(result))


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("q", type=Path)
    p.add_argument("--check", action="store_true")
    p.add_argument("--cpus", default="0,1,2,3")
    args = p.parse_args()
    run(args.q.resolve(), affinity(args.cpus), args.check)
