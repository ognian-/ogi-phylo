"""Exploratory winner-only automatic proof ladder after the sealed live trial."""

import argparse
import threading
from pathlib import Path
from unittest.mock import patch

import cursors_panel_native as engine
from construct_panel_donors import seal
from cursors_panel_plan import LIVE_CAP
from directed_oracle import native as load_graph
from directed_oracle import parse_tree
from frontier_actions import require, table
from geo_actions import affinity
from memory_panel_runs import lanes
from preserve_panel_owners import credential
from reach_panel_runs import pin
from response_schedule import save
from survive_predict import read_rows

STAGES = ((1_000_000, 16_000_000), (2_000_000, 24_000_000))


def pay(w, root, spec, winner, initial, spent, cpu, check):
    c = spec["case"]
    graph = load_graph(Path(spec["source"]))
    basis = graph.reference, parse_tree(graph, literal=True)[0]
    rows = []
    floor, owner = int(initial["lower"]), initial["proof"]
    for i, (production, replay) in enumerate(STAGES):
        room = LIVE_CAP - spent
        require(2 * (production + replay) <= room, "stage not affordable")
        base = root / c / str(i)
        base.mkdir(parents=True, exist_ok=True)
        save(
            base / "request.json",
            {
                "work": room,
                "winner": winner["literal"],
                "production": production,
                "replay": replay,
            },
            check,
        )
        r = engine.native(
            w,
            base,
            spec,
            basis,
            winner["arm"],
            "terminal",
            winner,
            room,
            False,
            {},
            cpu,
            check,
        )
        require(
            r["score"] == int(winner["score"]) and r["work"] <= room, "changed winner"
        )
        if r["proof"]:
            evidence, _ = credential(
                Path(r["proof"]), spec["alignment"], spec["reference"]
            )
            require(evidence == r["lower"], "wrong proof")
        if floor < r["lower"]:
            floor, owner = r["lower"], r["proof"]
        spent += r["work"]
        rows.append(
            {
                **r,
                "rung": i + 1,
                "original": initial["lower"],
                "kept": floor,
                "owner": owner,
                "spent": spent,
            }
        )
    return rows


def run(w, cpus, check):
    root = w / "panel/ladder"
    root.mkdir(exist_ok=True)
    live = w / "panel/live"
    lock = live / "report.json"
    pin(lock)
    seal(root / "lock.json", [lock, Path(__file__), Path(engine.__file__)], check)
    specs = {r["case"]: r for r in read_rows(w / "panel/roster.tsv")}
    winners = {r["witness"]: r for r in read_rows(live / "calls.tsv")}
    rows = [
        r
        for r in read_rows(live / "results.tsv")
        if r["method"] == "linear" and int(r["defer"])
    ]

    def allowances(limit, step, defer):
        require(step == "terminal" and not defer, "nonterminal")
        # Each worker reads the same fixed ladder independently.
        p, v = STAGES[state.rung]
        state.rung += 1
        return p, v, v

    state = threading.local()

    def task(r, cpu):
        state.rung = 0
        return pay(
            w,
            root,
            specs[r["case"]],
            winners[r["witness"]],
            r,
            int(r["used"]),
            cpu,
            check,
        )

    with patch.object(engine, "allowances", allowances):
        data = [r for batch in lanes(rows, cpus, task) for r in batch]
    path = root / "results.tsv"
    table(path, data, check=check or path.exists())
    seal(root / "summary.json", [root / "lock.json", path], check)
    print(
        "ladder",
        [
            (r["case"], r["rung"], r["original"], r["lower"], r["kept"], r["spent"])
            for r in data
        ],
    )


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("q", type=Path)
    p.add_argument("--check", action="store_true")
    p.add_argument("--cpus", default="1")
    args = p.parse_args()
    run(args.q.resolve(), affinity(args.cpus), args.check)
