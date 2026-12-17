"""Post hoc shell coverage and matched effect of pricing an additional local exchange."""

import argparse
from collections import defaultdict
from pathlib import Path

from alternatives_rights import read_rows, verify_pins
from frontier_actions import require, table
from horizons_race_events import CLOCKS, GROUPS, cohort, key
from horizons_race_grade import enroll
from horizons_race_history import decode
from horizons_race_metrics import effect, totals

PARTS = (
    "active",
    "nnistrict",
    "nnitie",
    "nniup",
    "sprstrict",
    "sprtie",
    "sprup",
    "both",
    "one",
    "neither",
)


def coverage(births):
    values = []
    for group in GROUPS:
        for period in CLOCKS:
            n = sum(q["group"] == group and int(q["period"]) == period for q in births)
            rows = [
                q for q in births if q["group"] == group and int(q["period"]) == period
            ]
            require(sum(q["kind"] in PARTS for q in rows) == n, "unrecognized birth")
            for kind in ("all", *PARTS):
                sample = [q for q in rows if kind in (q["kind"], "all")]

                def share(predicate, sample=sample):
                    return sum(float(q["share"]) for q in sample if predicate(q))

                values.append(
                    {
                        "group": group,
                        "period": period,
                        "kind": kind,
                        "n": len(sample),
                        "mass": share(lambda q: True),
                        "late": share(lambda q: int(q["tick"]) > 2),
                        "known_slot": share(lambda q: int(q["known_slot"])),
                        "exposed": share(lambda q: int(q["children"]) == 2),
                        "same": share(lambda q: q["now"] or q["end"]),
                        "same_strict": share(
                            lambda q: any(int(q[k]) < 0 for k in ("now", "end") if q[k])
                        ),
                        "other": share(lambda q: q["other_now"] or q["other_end"]),
                        "nni": share(lambda q: q["nni"]),
                    }
                )
    return values


def accounts(h, rows):
    count = 0
    views = {}
    for period in CLOCKS:
        root = cohort(h, period)
        verify_pins(root / "audit.json")
        for r in read_rows(root / "accounts.tsv"):
            views[(r["group"], r["case"], period, r["policy"])] = r
    for k, q in rows.items():
        for policy, outcome in [
            ("01", q["stop"]),
            *((o["policy"], o) for o in q["outcomes"]),
        ]:
            p = views[(*k, policy)]
            for f in (
                "price",
                "jobs",
                "floor",
                "total",
                "producer",
                "verify",
                "proof_work",
                "other",
            ):
                require(
                    int(p["score" if f == "price" else f]) == outcome[f], f"bad {f}"
                )
            require(int(p["reserve"]) == 4_000_000, "tariff")
            count += 1
    print("Reconciled", count, "native receipts", flush=True)


def check_longitudinal(h):
    rows = decode(h / "race/design.json.gz")
    for a, b in zip(rows[:80], rows[80:], strict=True):
        require((a | {"period": 3}) == b, "shared design across caps")


def score(h, check):
    root = h / "race"
    rows, _ = enroll(root)
    accounts(h, rows)
    check_longitudinal(h)
    births = read_rows(root / "births.tsv")
    catalog = {
        (q["group"], q["case"], int(q["arm"])): q
        for q in read_rows(root / "expanded.tsv")
    }
    mass = defaultdict(float)
    for r in births:
        mass[(*key(r), int(r["arm"]))] += float(r["share"])
    for k, q in rows.items():
        for i, v in enumerate(q["outcomes"]):
            require(abs(mass[(*k, i)] - v["unassigned"]) < 1e-8, "missing births")
    panels = []
    for g in GROUPS:
        for p in CLOCKS:
            frame = [q for (group, case, t), q in rows.items() if group == g and t == p]
            for m in ("now", "end", "both"):
                for q in frame:
                    pair = [catalog[g, q["case"], arm] for arm in (0, 1)]
                    strikes = [
                        min(int(r["now"]), int(r["end"])) if m == "both" else int(r[m])
                        for r in pair
                    ]
                    gap = strikes[0] - strikes[1]
                    fallback = int(q["votes"]["greedy4"]["first"])
                    q["votes"][m] = {"first": str(int(gap > 0) if gap else fallback)}
                row = totals(frame, m)
                fees = [int(catalog[g, q["case"], 0]["fee"]) for q in frame]
                panels.append(
                    {
                        "group": g,
                        "period": p,
                        **row,
                        **effect(frame, m, "greedy4"),
                        "inventory_charge": sum(fees),
                        "inventory_fits": sum(v <= 4000000 for v in fees),
                    }
                )
    for name, data in (("coverage", coverage(births)), ("locality", panels)):
        path = root / (name + ".tsv")
        table(path, data, check=check or path.exists())


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("h", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    score(args.h.resolve(), args.check)
