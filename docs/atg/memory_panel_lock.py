"""Require a complete pre-acquisition choice for every founder, clock and policy."""

import math
import re
from collections import defaultdict
from itertools import product
from pathlib import Path

from frontier_actions import digest, read, require
from memory_panel_plan import CLOCKS, MODELS
from reach_panel_runs import pin
from survive_predict import read_rows


def validate(roster, rows, predictions, decisions):
    specs = {r["case"]: r for r in roster}
    offers = {}
    for r in rows:
        key = r["case"], r["parent"]
        require(
            key[0] in specs
            and re.fullmatch("p[0-9]{3,}", key[1])
            and key not in offers
            and r["status"] == "offer"
            and r["before"] == specs[key[0]]["admission"]
            and int(r["price"]) < int(r["before"]),
            "bad physical offer",
        )
        offers[key] = r
    triples = set(product(specs, MODELS, CLOCKS))

    def who(r):
        return r["case"], r["method"], r["schedule"]

    require(
        len(decisions) == len(triples) and set(map(who, decisions)) == triples,
        "missing decision",
    )
    expected = {(c, m, k, p) for c, p in offers for m, k in product(MODELS, CLOCKS)}
    require(
        len(predictions) == len(expected)
        and {(*who(r), r["parent"]) for r in predictions} == expected,
        "incomplete forecast",
    )
    options = defaultdict(list)
    for r in predictions:
        p = offers[r["case"], r["parent"]]
        require(
            float(r["arrival"]) == int(p["price"])
            and all(
                math.isfinite(float(r[t]))
                for t in ("arrival", "search1", "search2", "search3", "search4", "work")
            )
            and float(r["work"]) >= 0,
            "invalid response",
        )
        options[who(r)].append(r)
    union = set()
    for d in decisions:
        choices = options[who(d)]
        if not choices:
            require(d["parent"] == "ordinary", "missing fallback")
            continue
        winner = min(choices, key=lambda a: (float(a["search4"]), a["parent"]))[
            "parent"
        ]
        if d["method"] == "price":
            require(
                winner
                == min(choices, key=lambda a: (float(a["arrival"]), a["parent"]))[
                    "parent"
                ],
                "different price tie",
            )
        require(winner == d["parent"], "changed choice")
        union.add((d["case"], winner))
    return [(specs[c], offers[c, p]) for c, p in sorted(union)]


def nominations(m, roster):
    root = m / "temporal"
    files = [
        root / "fresh/parents.tsv",
        root / "predictions.tsv",
        root / "decisions.tsv",
    ]
    lock = root / "lock.json"
    frozen = read(lock)
    pin(lock)
    for f in files:
        require(frozen[str(f)] == digest(f), "changed forecast input")
    rows, predictions, decisions = map(read_rows, files)
    tasks = validate(roster, rows, predictions, decisions)
    for r in rows:
        for field in ("neutral", "child"):
            path = Path(r[field])
            require(
                path.is_absolute() and digest(path) == r[field + "_sha"],
                "changed nomination",
            )
    return tasks, [Path(__file__), lock, *files]
