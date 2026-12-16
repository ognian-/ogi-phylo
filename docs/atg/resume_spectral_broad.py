"""Enumerate equal NNI starts and retain the best distinct realizable two-step reply."""

import argparse
import sys
import time
from pathlib import Path

import frontier_trials as ft
import geo_panel as ep
from construct_spectral_graph import Landscape
from frontier_actions import digest, read, require, write
from phase_tie_repair import materialize, rooted, snapshot
from resume_spectral_data import ALL, SEED
from resume_spectral_geometry import binary
from survive_predict import read_rows


def neighbors(t):
    if isinstance(t, str):
        return
    for side, other in (t, t[::-1]):
        if not isinstance(side, str):
            for x, y in (side, side[::-1]):
                yield (y, (x, other))
            for z in neighbors(side):
                yield (z, other)


def proposals(graph, t, banned):
    start = graph.score(t)
    count = 0
    neutral = []
    entries = {}
    for raw in neighbors(t):
        first = rooted(raw)
        if graph.score(first) != start:
            continue
        neutral.append(first)
        for gain, child in graph.moves(first).values():
            replies = graph.moves(child)
            for extra, t2 in list(replies.values()) or [(0, child)]:
                count += 1
                end = rooted(t2)
                if end in banned:
                    continue
                key = (start - gain - extra, repr(first))
                if end not in entries or key < entries[end][0]:
                    entries[end] = (key, first)
    require(len(neutral) == len(set(neutral)), "duplicate neutral")
    winner = min(
        entries,
        key=lambda k: (entries[k][0][0], repr(k), entries[k][0][1]),
        default=None,
    )
    meta = {"ties": len(neutral), "paths": count, "distinct": len(entries)}
    if winner is None:
        return None, meta
    (cost, _), initial = entries[winner]
    require(graph.score(winner) == cost < start, "disconnected offer")
    return (initial, winner, cost), meta


def prepare(q, check):
    sys.path.insert(0, str(ft.TESTS))
    import repl  # noqa:F401

    root = q / "spectral"
    tic = time.process_time_ns()
    wall = time.monotonic_ns()
    freeze = read(root / "freeze.json")
    ep.require_pins(root, freeze["inputs"])
    roster = q / "policy/roster.tsv"
    files = [root / "freeze.json", root / "broad-plan.json", roster, Path(__file__)]
    pins = {str(p): digest(p) for p in files}
    records = []
    menus = read_rows(root / "donors.tsv")
    for spec in read_rows(roster):
        case = spec["case"]
        path = Path(spec["snapshot"]) / "witness.pb"
        pins[str(path)] = digest(path)
        t, basis, start = snapshot(path)
        r = {
            "case": case,
            "before": start,
            "status": "nonbinary",
            "ties": 0,
            "paths": 0,
            "distinct": 0,
            "price": None,
            "neutral": None,
            "neutral_sha": None,
            "child": None,
            "child_sha": None,
        }
        records.append(r)
        if not binary(t):
            continue
        x = ft.data(f"literal-{SEED}/{case}")
        banned = set()
        existing = [d for d in menus if d["case"] == case]
        require(len(existing) == len(ALL), "menu")
        for d in existing:
            source = Path(d["donor"])
            require(digest(source) == d["sha"], "menu drift")
            banned.add(snapshot(source)[0])
        graph = Landscape(x)
        require(graph.score(t) == start, "start")
        result, counters = proposals(graph, t, banned)
        r.update(counters)
        if result is None:
            r["status"] = "empty"
            continue
        neutral, child, price = result
        r.update(status="offer", price=price)
        folder = root / "unseen" / case
        if not check:
            folder.mkdir(parents=True, exist_ok=True)
        for name, tree, expected in (
            ("neutral", neutral, start),
            ("child", child, price),
        ):
            f = folder / (name + ".pb")
            require(f.exists() or not check, "missing proposal")
            require(
                materialize(x, tree, f) == expected
                and snapshot(f) == (tree, basis, expected),
                "Sankoff readback",
            )
            r[name] = str(f)
            r[name + "_sha"] = digest(f)
    data = ep.tsv(records)
    lock = {"inputs": pins, "files": {"unseen.tsv": ep.sha(data)}}
    files = {"unseen.tsv": data, "unseen.json": ep.encode(lock)}
    ep.publish(root, files, check)
    elapsed = {
        "cpu": (time.process_time_ns() - tic) / 1e9,
        "wall": (time.monotonic_ns() - wall) / 1e9,
    }
    if not check:
        write(root / "unseen-cost.json", elapsed)
    print(
        ep.sha(files["unseen.json"]),
        elapsed,
        sum(r["status"] == "offer" for r in records),
    )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    prepare(args.archive.resolve(), args.check)
