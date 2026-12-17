"""Exploratory coverage of unseen joins by one-step physical exchanges. No new native runs."""

import argparse
from collections import defaultdict
from concurrent.futures import ProcessPoolExecutor
from functools import cache
from pathlib import Path
from time import process_time_ns

from alternatives_rights import verify_pins
from frontier_actions import digest, ledger, require, table
from futures_tail_paths import neighbors, snapshot
from horizons_race_events import SEED, code, cohort, labels
from horizons_race_history import decode
from reversals_race_geometry import prefix
from stitches_rights import fee


def cut(tree):
    if isinstance(tree, str):
        return
    for branch, sib in (tree, tree[::-1]):
        yield branch, sib
        for pruned, remainder in cut(branch):
            yield pruned, (remainder, sib)


def insert(tree, p):
    yield (tree, p)
    if not isinstance(tree, str):
        for x, y in (tree, tree[::-1]):
            for b in insert(x, p):
                yield (b, y)


def spr(tree):
    for p, r in cut(tree):
        yield from insert(r, p)


def joiner(x):
    tips = {v: 1 << i for i, v in enumerate(sorted(x["leaves"]))}

    @cache
    def inner(t):
        if isinstance(t, str):
            return tips[t], frozenset()
        (a, p), (b, q) = map(inner, t)
        return a | b, p | q | {(min(a, b), max(a, b))}

    def collect(t):
        a, b = inner(t)
        return b | {(0, a)}

    return collect


def scan(trees, price, join, operator, occupied):
    best = defaultdict(lambda: 10**9)
    gain = 0
    count = 0
    for tree in dict.fromkeys(trees):
        start = price(tree)
        for neighbor in operator(tree):
            count += 1
            delta = price(neighbor) - start
            gain = max(gain, -delta)
            for p in join(neighbor) - occupied:
                best[p] = min(best[p], delta)
    return dict(best), gain, count


def inventory(h, record):
    start = process_time_ns()
    group, case = record["group"], record["case"]
    x = labels(SEED, case, group)
    folder = cohort(h, 1) / "live" / group / case / "01"
    _, paths, chart, _pins, price = prefix(folder, x, [])
    join = joiner(x)
    trees = [*paths[0], *paths[1], *chart]
    occupied = set().union(*(join(t) for t in trees))
    active = join(chart[-1])
    require(set(record["names"]) == set(map(code, occupied - active)), "new geometry")
    clades = {mask for p in occupied for mask in p}
    arms = [{"group": group, "case": case, "arm": i} for i in (0, 1)]
    # Include any NNI from all 17 observations and projections.
    nni, _, count = scan(trees, price, join, neighbors, occupied)
    nni_time = process_time_ns()
    attach = []
    for arm, path in zip(arms, paths, strict=True):
        # Commitments use only the last paid cursor and its deterministic greedy endpoint.
        frame = []
        for i, k in ((2, "now"), (6, "end")):
            before = process_time_ns()
            nearby, extra, n = scan([path[i]], price, join, spr, occupied)
            frame.append(nearby)
            arm[k] = price(path[i]) - extra
            arm[k + "_eval"] = n
            arm[k + "_size"] = len(nearby)
            arm[k + "_strict"] = sum(d < 0 for d in nearby.values())
            arm[k + "_ns"] = process_time_ns() - before
        attach.append(frame)
    timing = {
        "nni_eval": count,
        "nni_size": len(nni),
        "nni_strict": sum(d < 0 for d in nni.values()),
        "nni_ns": nni_time - start,
        "full_ns": process_time_ns() - start,
    }
    timing["fee"] = fee(timing["full_ns"])
    for arm in arms:
        arm.update(timing)
    return join, active, occupied, clades, nni, attach, arms


def classify(p, active, nni, attach, clades):
    deltas = [frame.get(p, 10**9) for arm in attach for frame in arm]
    best = min(deltas, default=10**9)
    if p in active:
        return "active"
    if p in nni:
        return "nni" + ("strict" if nni[p] < 0 else "tie" if nni[p] == 0 else "up")
    if best < 10**9:
        return "spr" + ("strict" if best < 0 else "tie" if best == 0 else "up")
    known = sum(side in clades for side in p)
    return ("neither", "one", "both")[known]


def purchase(job):
    h, short, long = job
    join, active, occupied, clades, nni, attach, arms = inventory(h, short)
    rows = []
    for q in (short, long):
        group, case, period = q["group"], q["case"], q["period"]
        for i, outcome in enumerate(q["outcomes"]):
            run = cohort(h, period) / "live" / group / case / outcome["policy"] / "run"
            events = [
                e
                for e in ledger(run)
                if e["event"] == "commit" and e["reason"] == "search"
            ]
            previous = active
            old = q["prices"][-1]
            unmatched = 0.0
            for tick, e in enumerate(events[2:], 1):
                file = run / e["snapshot"] / "witness.pb"
                require(digest(file) == e["witness_sha256"], "wrong witness")
                current = join(snapshot(file)[0])
                born = current - previous
                drop = old - e["total"]
                if drop:
                    share = drop / len(born)
                    for p in sorted(born):
                        if p in occupied - active:
                            continue
                        category = classify(p, active, nni, attach, clades)
                        rows.append(
                            {
                                "group": group,
                                "case": case,
                                "period": period,
                                "arm": i,
                                "tick": tick,
                                "name": code(p),
                                "share": share,
                                "kind": category,
                                "present": int(p in active),
                                "known_slot": int(sum(p) in clades),
                                "children": sum(1 for c in p if c in clades),
                                "nni": nni.get(p, ""),
                                "now": attach[i][0].get(p, ""),
                                "end": attach[i][1].get(p, ""),
                                "other_now": attach[1 - i][0].get(p, ""),
                                "other_end": attach[1 - i][1].get(p, ""),
                            }
                        )
                        unmatched += share
                old, previous = e["total"], current
            require(
                abs(unmatched - outcome["unassigned"]) < 1e-8,
                "price attribution mismatch",
            )
    return rows, arms


def study(h, check):
    root = h / "race"
    verify_pins(root / "outcomes.json")
    rows = decode(root / "truth.json.gz")
    receipts = []
    evidence = []
    with ProcessPoolExecutor(2) as pool:
        for i, (events, details) in enumerate(
            pool.map(
                purchase, [(h, *p) for p in zip(rows[:80], rows[80:], strict=True)]
            ),
            1,
        ):
            evidence.extend(events)
            receipts.extend(details)
            if i % 10 == 0:
                print(i, len(evidence), details[0]["fee"], flush=True)
    for k, data in (("expanded", receipts), ("births", evidence)):
        path = root / (k + ".tsv")
        if k == "expanded" and (check or path.exists()):
            from alternatives_rights import read_rows

            for old, new in zip(read_rows(path), data, strict=True):
                for name in new:
                    if name.endswith("_ns") or name == "fee":
                        new[name] = old[name]
                require(fee(int(new["full_ns"])) == int(new["fee"]), "fee mismatch")
        table(path, data, check=check or path.exists())


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("h", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    study(args.h.resolve(), args.check)
