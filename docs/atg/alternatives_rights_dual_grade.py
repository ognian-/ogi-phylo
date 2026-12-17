"""Measure merged versus separate rights using the same two NNI derivations."""

import argparse
from pathlib import Path

from alternatives_rights_dual import ORDERS
from alternatives_rights_grade import CAPS, intervals, last, path_events
from alternatives_rights_race import (
    choose,
    decide,
    read_rows,
    require,
    seal,
    setup,
    table,
    verify_pins,
)

METHODS = ("incumbent", "all4", *ORDERS, "race")


def frontier(history):
    """Keep earlier publications in a race when the second branch starts higher."""
    upper = None
    for p in history:
        if upper is None or p["score"] < upper:
            upper = p["score"]
        p["score"] = upper
        require(p["floor"] <= upper, "proof greater than retained winner")
    return history


def grade(archive, check):
    root = archive / "rights"
    base = root / "dual"
    locks = [
        base / s
        for s in ("ready.json", "dispatch.json", "race-ready.json", "race.json")
    ]
    locks.append(root / "grade/audit.json")
    for p in locks:
        verify_pins(p)
    initial, broad, stages, candidates = setup(archive)
    merged = {
        (r["case"], r["method"], int(r["stage"])): r
        for r in read_rows(base / "native.tsv")
    }
    tails = {r["case"]: r for r in read_rows(base / "race.tsv")}
    outcomes = []
    matched = []
    for c, q in candidates.items():
        enabled = choose(q)
        if enabled:
            left, right = [merged[c, m, 2] for m in ORDERS]
            winner = decide(q, stages[2], c)
            require(tails[c]["winner"] == winner, "decision drift")
            matched.append(
                {
                    "case": c,
                    "match_grammar": int(left["grammar"] == right["grammar"]),
                    "match_witness": int(left["winner"] == right["winner"]),
                    "match_order": int(left["ordered"] == right["ordered"]),
                    "paths_left": left["paths"],
                    "paths_right": right["paths"],
                    "winner": winner,
                }
            )
        for method in METHODS:
            keys = (
                (method,) if method in ("incumbent", "all4") else ("all4", "incumbent")
            )
            quote = sum(int(q[k]["producer_work"]) for k in keys)
            parts = [("initial", initial[c]), ("broad", broad[c])]
            if method in ORDERS and enabled:
                parts.extend((f"job{n}", merged[c, method, n]) for n in stages)
            elif method == "race" and enabled:
                parts.extend(
                    [
                        ("job2", stages[2][c, q["all4"]["branch"]]),
                        ("job4", stages[2][c, q["incumbent"]["branch"]]),
                        ("job6", stages[4][c, tails[c]["branch"]]),
                        ("job8", tails[c]),
                    ]
                )
            else:
                branch = q[method if method in ("all4", "incumbent") else "all4"][
                    "branch"
                ]
                parts.extend(
                    (f"job{n}", stage[c, branch]) for n, stage in stages.items()
                )
            events = frontier(path_events(parts, quote))
            require(events[-1]["jobs"] == 8, "unmatched effort")
            result = {
                "case": c,
                "method": method,
                "active": int(enabled),
                "delivery": int(parts[2][1]["delivery"]),
                "work": events[-1]["paid"],
                "floor": events[-1]["floor"],
                "producer": quote,
            }
            for i in [2, 4, 6, 8]:
                # End of the current pair before a fresh admission with the same job count.
                result[f"job{i}"] = next(r["score"] for r in events if r["jobs"] == i)
            for cap in CAPS:
                p = last(events, cap * 1_000_000)
                result[f"cap{cap}"] = p["score"]
                result[f"proof{cap}"] = p["floor"]
            outcomes.append(result)
    totals = []
    comparisons = []
    for m in METHODS:
        rows = [r for r in outcomes if r["method"] == m]
        totals.append(
            {
                "method": m,
                **{
                    k: sum(r[k] for r in rows)
                    for k in rows[0]
                    if k not in ("case", "method", "active")
                },
            }
        )
        for ref in ("incumbent", "all4"):
            if ref == m:
                continue
            base_cases = {r["case"]: r for r in outcomes if r["method"] == ref}
            for key in ["delivery", "job2", "job4", "job6", "job8", "cap256"]:
                comparisons.append(
                    {
                        "method": m,
                        "ref": ref,
                        "price": key,
                        **intervals(
                            [r[key] - base_cases[r["case"]][key] for r in rows]
                        ),
                    }
                )
    files = []
    for name, rows in [
        ("outcomes", outcomes),
        ("totals", totals),
        ("comparisons", comparisons),
        ("matched", matched),
    ]:
        path = base / f"{name}.tsv"
        table(path, rows, check=check or path.exists())
        files.append(path)
    seal(base / "audit.json", [Path(__file__).resolve(), *locks, *files], check)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    grade(args.archive.resolve(), args.check)
