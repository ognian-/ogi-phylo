"""Reconcile producer identities, first appearances and published clade retention."""

import argparse
import time
from collections import defaultdict
from pathlib import Path

import frontier_trials as ft
from foundry_time_data import Physical
from frontier_actions import digest, ledger, read, require, table
from phase_tie_repair import snapshot
from survive_predict import read_rows

ARMS = ("greedy", "diversity", "compensation", "minimax", "direct", "spectral")
STEPS = ("step0", "step2", "tail4")


def clades(g, path):
    tree, _, cost = snapshot(path)
    require(cost == g.price(tree), "snapshot price")
    return g.state(tree)[0], cost


def complete(path):
    return (path / "tail4/check.json").is_file()


def observed(g, path):
    jobs = []
    stages = []
    for segment in STEPS:
        folder = path / segment
        run = folder / "run"
        pending = []
        for i in range(2 if segment == "tail4" else 1):
            stage = run / f"search-{i:06}"
            for e in ledger(stage):
                if e["event"] == "enrichment-offer" and e["admitted"]:
                    pending.append(clades(g, Path(e["path"]))[0])
                if e["event"] == "enrichment-job":
                    jobs.append((e["kind"], e["input_TOTAL"], set().union(*pending)))
                    pending = []
            require(
                not pending and len(jobs) == 2 * (len(stages) + 1), "job accounting"
            )
            stages.append(clades(g, stage / "witness.pb"))
        require(
            stages[-1][1] == read(folder / "check.stdout")["best_checked"]["TOTAL"],
            "receipt mismatch",
        )
    return jobs, stages


def summarize(item, initial, reference, admission, jobs, stages):
    strict = set(item["strict"])
    new = set(item["new"])
    # These clades occur in neither the original founder nor the two proposals.
    outside = strict - initial - new
    reached = set()
    seen = set()
    events = []
    for j, (kind, cost, offered) in enumerate(jobs):
        first = (offered & outside) - seen
        featured = (offered & strict) - reached
        seen.update(first)
        reached.update(featured)
        end = jobs[j + 1][1] if j + 1 < len(jobs) else stages[-1][1]
        require(
            cost >= end and (j % 2 == 0 or end == stages[j // 2][1]), "pair continuity"
        )
        final = stages[-1][0]
        events.append(
            {
                "job": j + 1,
                "kind": kind,
                "gain": cost - end,
                "first": len(featured),
                "outside": len(first),
                "survive": len(first & final),
                "ids": ",".join(map(str, sorted(first))),
            }
        )
    path = set().union(*(s for s, _ in stages))
    background = set().union(*(s for s, _ in reference))
    end = stages[-1][0]
    kept = len(end & new) / max(1, len(new))
    return {
        "price": item["price"],
        "score": stages[-1][1],
        "gain": reference[-1][1] - stages[-1][1],
        "p_win": int(reference[-1][1] > stages[-1][1]),
        "protect": kept,
        "p_paths": int(any(k == "paths" for k, _, _ in jobs)),
        "p_paid": int(any(k == "paid" for k, _, _ in jobs)),
        "p_reply": int(bool(path & strict)),
        "ordinary_gain": item["before"] - reference[-1][1],
        "strict": len(strict),
        "strict_reached": len(path & strict),
        "strict_end": len(end & strict),
        "introduced": len(new),
        "held_at_admission": len(new & admission),
        "held_at_end": len(new & end),
        "without_donor": len(new & reference[-1][0]),
        "outside": len(outside),
        "offered": len(seen),
        "published": len(outside & path),
        "final": len(outside & end),
        "unoffered": len(outside & path - seen),
        "background": len(outside & background),
        "unique": len(outside & path - background),
        **{f"job{(i + 1) * 2}": v for i, (_, v) in enumerate(stages)},
    }, events


def process(u, check, wait):
    root = u / "time"
    panel = read(root / "fresh.json")
    pref = u / "panel"
    tic = time.monotonic()

    def awaiting(condition):
        while wait and not condition():
            require(time.monotonic() - tic < 2000, "paid branches not ready")
            time.sleep(2)
        require(condition(), "missing branches")

    awaiting(lambda: (pref / "guided-map.tsv").is_file())
    arms = read_rows(pref / "guided-map.tsv")
    offers = {(o["case"], o["parent"]): o for o in read_rows(u / "policy/offers.tsv")}
    roots = {
        r["case"]: Path(r["snapshot"]) / "witness.pb"
        for r in read_rows(pref / "roster.tsv")
    }
    keys = defaultdict(list)
    for r in arms:
        if r["arm"] not in ARMS:
            continue
        c, p = r["case"], r["parent"]
        o = offers[c, p]
        keys[c, o["neutral_sha"], o["child_sha"]].append(r)
    require(sum(len(x) for x in keys.values()) == 64 * 6, "expected fixed allocations")
    answers = []
    events = []
    last = None
    for (c, a, b), batch in sorted(keys.items()):
        branches = pref / "branches" / c
        if last != c:
            g = Physical(ft.data(f"literal-7719320/{c}"))
            initial, _ = clades(g, roots[c])
            awaiting(lambda branches=branches: complete(branches / "path-first"))
            _, reference = observed(g, branches / "path-first")
            last = c
        actual = batch[0]["actual"]
        path = branches / actual
        awaiting(lambda path=path: complete(path))
        zero = path / "step0/run"
        require(
            [digest(p) for p in sorted(zero.glob("donor-*.pb"))] == [a, b],
            "ordered donor mismatch",
        )
        admitted, price = clades(g, max(zero.glob("grammar-*/witness.pb")))
        jobs, stages = observed(g, path)
        p = batch[0]["parent"]
        item = panel[c]["offers"][p]
        require(item["price"] == price == jobs[0][1], "arrival mismatch")
        values, trace = summarize(item, initial, reference, admitted, jobs, stages)
        key = f"{a}/{b}"
        title = {"case": c, "actual": actual, "key": key}
        answers.append(
            {
                **title,
                "arms": ",".join(sorted(v["arm"] for v in batch)),
                "parent": p,
                "schedule": "early5",
                **values,
            }
        )
        events.extend({**title, **e} for e in trace)
        if len(answers) % 25 == 0:
            print(len(answers), c, flush=True)
    table(root / "chronicle.tsv", answers, check)
    table(root / "events.tsv", events, check)
    print("traced", len(answers), len(events), time.monotonic() - tic, flush=True)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("u", type=Path)
    cli.add_argument("--check", action="store_true")
    cli.add_argument("--watch", action="store_true")
    args = cli.parse_args()
    process(args.u.resolve(), args.check, args.watch)
