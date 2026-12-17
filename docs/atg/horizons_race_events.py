"""Physical production occurrences at paid, projected and published witnesses."""

from pathlib import Path

import numpy as np
from frontier_actions import digest, ledger, require
from futures_tail_paths import snapshot
from horizons_panel_start import SEED, inputs
from reversals_race_geometry import alignment, prefix, state_function

REVERSE = "atg-reversals.kWiz1OWq"
PRIOR = "atg-futures.nXwQj86H"
GROUPS = {"base": 64, "multi": 16}
KINDS = ("displaced", "alternative", "latent")
CLOCKS = (1, 3)
OBSERVED = ([0, 1, 2], [7, 8, 9], [14, 15, 16])
TIMES = np.array([0, 2, 3, 8, 9, 10, 11, 0, 5, 6, 8, 9, 10, 11, 1, 4, 7])


def paths(period):
    return ("01" + "0" * (2 * period), "01" + "1" * (2 * period))


def cohort(root, period):
    return root / "panel" / "long" if period == 3 else root / "panel"


def labels(seed, case, group):
    return (
        inputs(case, group == "multi")
        if seed == SEED
        else alignment(seed, case, group == "multi")
    )


def key(row):
    return row["group"], row["case"], int(row["period"])


def code(p):
    return ".".join(format(m, "x") for m in p)


def physical(folder, seed, group, case, files):
    x = labels(seed, case, group)
    probes, forward, chart, pins, price = prefix(folder, x, files)
    board = state_function(x)
    trees = [*forward[0], *forward[1], *chart]
    profiles = [board(t) for t in trees]
    prices = [price(t) for t in trees]
    require(
        all(
            v == sum(int(c.sum()) for c in f.values())
            for v, f in zip(prices, profiles, strict=True)
        ),
        "inconsistent site responses",
    )
    return profiles, {
        "seed": seed,
        "group": group,
        "case": case,
        "prices": prices,
        "probes": [list(p) for p in probes],
        "pins": pins,
    }


def candidates(profiles):
    active = profiles[-1].keys()
    previous = (profiles[14].keys() | profiles[15].keys()) - active
    literal = (
        set().union(*(profiles[j] for ids in OBSERVED[:2] for j in ids))
        - active
        - previous
    )
    future = set().union(*profiles) - active - previous - literal
    return {
        p: k
        for k, joins in zip(KINDS, (previous, literal, future), strict=True)
        for p in sorted(joins)
    }


def credits(base, price, steps, menu):
    """Split each certified price drop over all join births, even those outside the menu."""
    previous = set(base)
    hits = {}
    credited = {}
    amounts = []
    remaining = 0.0
    start = price
    for t, (current, new_price) in enumerate(steps, 1):
        gain = price - new_price
        require(gain >= 0, "increasing price")
        if gain:
            born = current - previous
            require(bool(born), "strict gain without topology change")
            for p in current & menu:
                hits.setdefault(p, t)
            per = gain / len(born)
            for p in sorted(born & menu):
                credited[p] = credited.get(p, 0.0) + per
            remaining += per * len(born - menu)
        previous, price = current, new_price
        amounts.append(gain)
    require(
        abs(sum(credited.values()) + remaining - (start - price)) < 1e-8,
        "price conservation",
    )
    return {
        "credited": {code(p): v for p, v in credited.items()},
        "touch": {code(p): t for p, t in hits.items()},
        "gains": amounts,
        "unassigned": remaining,
        "score": price,
        "saving": start - price,
    }


def resolve(row, trial, files):
    run = Path(trial["folder"]) / "run"
    board = state_function(labels(row["seed"], row["case"], row["group"]))
    files.append(run / "LEDGER.jsonl")
    commits = [
        e for e in ledger(run) if e["event"] == "commit" and e["reason"] == "search"
    ]
    base = commits[1]
    require(
        base["total"] == row["prices"][-1]
        and base["witness_sha256"] == row["pins"][-1],
        "stale paid chart",
    )
    steps = []
    for e in commits[2:]:
        path = run / e["snapshot"] / "witness.pb"
        files.append(path)
        require(digest(path) == e["witness_sha256"], "changed witness")
        t, _, cost = snapshot(path)
        require(cost == e["total"], "wrong score")
        steps.append((set(map(code, board(t))), cost))

    # Decode once so event identifiers remain exact integers in the accounting routine.
    def decode(parts):
        return {tuple(int(v, 16) for v in p.split(".")) for p in parts}

    result = credits(
        decode(row["active"]),
        base["total"],
        [(decode(s), q) for s, q in steps],
        decode(row["names"]),
    )
    require(int(trial["price"]) == result["score"], "missing endpoint")
    return result
