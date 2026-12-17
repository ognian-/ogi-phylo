"""Exploratory tie-breaking, price clipping and transfer to the longer held continuations."""

from time import process_time_ns

from alternatives_rights import read_rows
from frontier_actions import read, require, table
from reversals_race_fit import issue
from reversals_race_geometry import SEED, make
from reversals_race_grade import RESERVE, grade, inspect, locked, run, select
from stitches_rights import fee, owner

TIEBREAK = ("spectral", "direct", "shuffle", "reverse", "pair", "single")
LONG = ("01000000", "01111111")


def combine(votes, keys):
    amended = votes.copy()
    for k in keys:
        fast = votes[k, "greedy4"]
        close = abs(fast["gap"]) < 2
        conflict = fast["choose"] != votes[k, "gains"]["choose"]
        for m in TIEBREAK:
            rule = "vote_" + m
            choice = fast if close or not conflict else votes[k, m]
            amended[k, rule] = {**choice, "method": rule}
    return amended


def clip(votes, rows):
    for k, q in rows.items():
        a, b, chart = q["prices"]
        f = chart[-1]
        margin = min(a[-1], f) - min(b[-1], f)
        decision = int((margin or q["gap"]) > 0)
        votes[k, "clipped"] = {
            **votes[k, "greedy4"],
            "method": "clipped",
            "margin": margin,
            "choose": decision,
        }


def mix(r):
    votes, design, costs = locked(r)
    trials = inspect(r / "panel", design)
    with_votes = combine(votes, design)
    clip(with_votes, design)
    selected = select(with_votes, design, costs, trials, ("0100", "0111"))
    first = {k: v for k, v in votes.items() if k[1] == "greedy4"}
    conflict = []
    for (key, _), v in first.items():
        if abs(v["gap"]) >= 2 and v["choose"] != votes[key, "gains"]["choose"]:
            a, b = [trials[key, t] for t in ("0100", "0111")]
            conflict.append(
                {
                    "group": key[0],
                    "case": key[1],
                    "gap": v["gap"],
                    "target": a["price"] - b["price"],
                    **{
                        name: votes[key, name]["choose"]
                        for name in ("greedy4", "gains", *TIEBREAK)
                    },
                }
            )
    return {
        "mixed": [
            r for r in grade(selected) if r["method"] not in {k[1] for k in votes}
        ],
        "contested": conflict,
    }


def transfer(r):
    root = r / "panel/long"
    _, small, short_costs = locked(r)
    design = {}
    fees = {}
    params = read(r / "race/model.json")
    votes = {}
    history = []
    for i, short in small.items():
        if int(i[1][-3:]) >= 16:
            continue
        tic = process_time_ns()
        q = make(root / "live" / i[0] / i[1] / LONG[0], SEED, *i, [])
        current = list(issue([q], params))
        elapsed = fee(process_time_ns() - tic)
        design[i] = q
        votes.update({(i, a["method"]): a for a in current})
        same = int(q == short)
        fees[i] = short_costs[i] if same else RESERVE
        history.append(
            {"group": i[0], "case": i[1], "matched": same, "observed": elapsed}
        )

    path = r / "race/long_trace.tsv"
    if not path.exists():
        table(path, history)
    for a, b in zip(history, read_rows(path), strict=True):
        require(
            owner(a) == owner(b)
            and a["matched"] == int(b["matched"])
            and (a["matched"] or int(b["observed"]) <= RESERVE),
            "transfer fee",
        )
        if not a["matched"]:
            fees[owner(a)] = int(b["observed"])
    trials = inspect(root, design, LONG, 88_000_000)
    extensions = combine(votes, design)
    clip(extensions, design)
    detail = select(extensions, design, fees, trials, LONG)
    return {"long_selected": detail, "long": grade(detail)}


if __name__ == "__main__":
    import sys

    if "--long" in sys.argv:
        sys.argv.remove("--long")
        run(transfer)
    else:
        run(mix)
