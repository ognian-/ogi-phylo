"""Exploratory third-branch admission. Freeze after primary results and before accessing triples."""

import argparse
import time
from pathlib import Path

from alternatives_race_model import CASES
from frontier_actions import digest, require, table, write
from preserve_race_lock import seal
from reach_panel_runs import pin
from repairs_race_model import MINIMUM, UNIT, keys
from survive_predict import read_rows


def gate(benefit, private, need, room):
    safe = room >= need + MINIMUM
    return {
        "safe": int(safe),
        "value": int(safe and (benefit > 0 or private > 0)),
        "joint": int(safe and benefit > 0 and private > 0),
    }


def plan(w):
    # The only outcomes consulted are the first two paid step2 calls common
    # to both scheduling paths. All other fields describe paid openings.
    clock = {(r["case"], r["parent"]): r for r in read_rows(w / "race/forecasts.tsv")}
    available = {
        (r["case"], r["arm"]): keys(r) for r in read_rows(w / "race/features.tsv")
    }
    fees = {r["case"]: int(r["fee"]) for r in read_rows(w / "panel/fees.tsv")}
    lookup = {
        r["folder"]: r
        for r in read_rows(w / "panel/live/calls.tsv")
        if r["step"] == "step2"
    }
    history = {c: [] for c in CASES}
    for r in read_rows(w / "panel/live/usages.tsv"):
        c = r["case"]
        if r["method"].startswith("candidate-") and r["step"] == "step2":
            history[c].append((r["method"].removeprefix("candidate-"), r))
    for c in CASES:
        bids = sorted(
            (r for (case, _), r in clock.items() if case == c),
            key=lambda q: -float(q["linear"]),
        )
        if not bids:
            continue
        x, y = bids
        a, b, d = x["leader"], x["parent"], y["parent"]
        calls = [r for k, r in history[c] if k == b]
        require([r["arm"] for r in calls] == [a, b][: len(calls)], "unpaid prefix")
        if calls:
            require(
                int(calls[0]["before"]) == 256 * UNIT - int(x["room"]) >= fees[c],
                "different intake",
            )
        done = len(calls) == 2 and all(
            int(lookup[r["folder"]]["complete"]) for r in calls
        )
        room = int(calls[-1]["after"]) if calls else 256 * UNIT - int(x["room"])
        private = len(available[c, d] - available[c, b] - available[c, a])
        need = sum(
            int(q[k])
            for q, k in [
                (y, "step2_parent"),
                (x, "tail4_leader"),
                (x, "tail4_parent"),
                (y, "tail4_parent"),
            ]
        )
        observed = 0
        if done:
            observed = max(
                0,
                int(lookup[calls[0]["folder"]]["score"])
                - int(lookup[calls[1]["folder"]]["score"]),
            )
        benefit = float(y["linear"]) - observed
        yield {
            "case": c,
            "leader": a,
            "first": b,
            "last": d,
            "private": private,
            "observed": observed,
            "benefit": benefit,
            "remaining": 256 * UNIT - room,
            "need": need,
            "complete": int(done),
            **gate(benefit, private, need, 256 * UNIT - room if done else 0),
        }


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("w", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    w = args.w.resolve()
    root = w / "race"
    pins = [root / "lock.json", w / "panel/live/summary.json"]
    for p in pins:
        pin(p)
    start = time.process_time()
    rows = list(plan(w))
    book = root / "expand.tsv"
    table(book, rows, check=args.check or book.exists())
    archive = root / "expand_cpu.json"
    if not args.check and not archive.exists():
        write(
            archive,
            {
                "cpu_s": time.process_time() - start,
                "sealed_utc": time.strftime("%FT%TZ", time.gmtime()),
            },
        )
    seal(root, [Path(__file__).resolve(), *pins, book, archive], "expand", args.check)
    print(len(rows), digest(root / "expand.json"))
