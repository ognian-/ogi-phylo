"""Founder-level trajectory, budget frontier and independent proof-owner contrasts."""

from pathlib import Path

import numpy as np
from alternatives_rights import read_rows, verify_pins
from construct_panel_donors import seal
from frontier_actions import ledger, require
from futures_rights import CAP, FORECAST, SEED, configuration
from futures_rights_grade import COST, STAGES
from futures_rights_run import POLICIES
from stitches_rights import owner, save

COUNTS = (
    "opening",
    "current",
    "admission",
    *STAGES,
    "price",
    "opening_floor",
    "predecessor_floor",
    "final_floor",
    "floor",
    "retained",
    "predecessor_gain",
    "jobs",
    "requested",
    "attempts",
    "verified",
    "total",
    "predecessor_work",
    *COST,
)
INTS = (*COUNTS, "challenger", "spent", "menu_fee")
BUDGETS = (16, 24, 32, 40, 48, 56)


def trajectory(r):
    # This point already includes the paid K32 predecessor evidence and any
    # purchased label admission. Terminal proof attempts appear in ledger order.
    earlier = max(r["predecessor_floor"], r["opening_floor"])
    work = r["spent"]
    score = (
        min(r["current"], r["challenger"])
        if r["mode"] in ("race", "both")
        else r["current"]
    )
    points = [(work, score, earlier, 0)]
    for e in ledger(Path(r["folder"]) / "run"):
        kind = e["event"]
        if kind == "commit":
            work = r["spent"] + e["online_used"]
            # Keep the separate incumbent while the alternate is restored.
            points.append((work, min(points[-1][1], e["total"]), earlier, e["jobs"]))
        elif kind == "proof":
            require(e["reason"] == "final", "unexpected proof")
            work += e["work"] + e["verify_work"]
            if e["verified"]:
                earlier = max(earlier, e["lower_bound"])
            points.append((work, points[-1][1], earlier, points[-1][3]))
    require(points[-1] == (r["total"], r["price"], r["floor"], r["jobs"]), "trajectory")
    require(
        points[0][0] <= min(BUDGETS) * 1_000_000 and points[-1][0] <= CAP,
        "frontier coverage",
    )
    return points


def cut(points, cap):
    avail = [p for p in points if p[0] <= cap]
    cost, score, floor, jobs = avail[-1]
    return {
        "price": score,
        "floor": floor,
        "jobs": jobs,
        "work": cost,
        "completed": int(len(avail) == len(points)),
    }


def contrast(a, b):
    # Positive signs favor the left policy through all fields.
    delta = b["price"] - a["price"]
    lower = a["floor"] - b["floor"]
    return {
        "saved": delta,
        "floor_change": lower,
        "saved_work": b["total"] - a["total"],
        "wins": int(delta > 0),
        "ties": int(delta == 0),
        "losses": int(delta < 0),
        "higher": int(lower > 0),
        "lower": int(lower < 0),
        "pareto": int(delta >= 0 and lower >= 0 and (delta or lower) > 0),
        "joint_gain": delta + lower,
        **{"saved_" + k: b[k] - a[k] for k in ("admission", *STAGES)},
    }


def bootstrap(rows, index, keys):
    stats = {}
    for k in keys:
        col = np.array([r[k] for r in rows], np.int64)
        quantiles = np.percentile(col[index].sum(axis=1), [2.5, 97.5])
        stats[k + "_lo"], stats[k + "_hi"] = [round(float(z), 3) for z in quantiles]
    return stats


def sumrows(rows, fields=None):
    return {f: sum(r[f] for r in rows) for f in (fields or rows[0])}


def band(gap):
    if gap <= 0:
        return "not_displaced"
    if gap < 5:
        return "1-4"
    if gap < 10:
        return "5-9"
    return "10+"


def diagnose(r):
    a, b, w = r["race"], r["both"], r["tbr8"]
    order = a["order"]
    gap = a["challenger"] - a["current"]
    return {
        "group": a["group"],
        "case": a["case"],
        "gap": gap,
        "band": band(gap),
        "order": order,
        "displaced": int(gap > 0),
        "continued": int("l" in order[2:]),
        "label_tail": int(order[2:] == "ll"),
        "jobs": a["jobs"],
        "initial_bonus": min(a["current"], a["challenger"]) - a["admission"],
        "vs_merged": b["price"] - a["price"],
        "vs_current": w["price"] - a["price"],
        "vs_extended": r["tbr12"]["price"] - a["price"],
        "cost_vs_current": a["total"] - w["total"],
        "vs_merged4": b["job4"] - a["job4"],
        "vs_current4": w["job4"] - a["job4"],
        "reversal": int(b["job4"] < a["job4"] and b["price"] > a["price"]),
        "strict_credit": int(a["price"] < b["price"]),
    }


def run(archive, check):
    root = archive / "rights"
    verify_pins(root / "grade.json")
    out = root / "report"
    out.mkdir(exist_ok=True)
    records, curves = {}, {}
    for r in read_rows(root / "contrasts.tsv"):
        g, c = owner(r)
        item = {**r, **{k: int(r[k]) for k in INTS}}
        records.setdefault(g, {}).setdefault(c, {})[r["mode"]] = item
        curves[g, c, r["mode"]] = trajectory(item)
    summaries = []
    pairs = []
    cuts = []
    matching = []
    diagnostics = []
    for group, data in records.items():
        all_cases = sorted(data)
        n = len(all_cases)
        require(n == (64 if group == "base" else 16), "sample")
        draws = np.random.default_rng(SEED).integers(n, size=(5000, n))
        for case in all_cases:
            cases = data[case]
            require(
                cases["race"]["admission"] == cases["both"]["admission"],
                "unequal admission",
            )
            diagnostics.append(diagnose(cases))
        for m in POLICIES:
            items = [data[c][m] for c in all_cases]
            summaries.append(
                {
                    "group": group,
                    "mode": m,
                    "n": n,
                    **sumrows(items, COUNTS),
                    "complete": sum(r["jobs"] == r["requested"] for r in items),
                    "terminal_proof": sum(r["final_floor"] > 0 for r in items),
                    "evidence": sum(r["floor"] > 0 for r in items),
                    "strict_predecessor": sum(r["predecessor_gain"] > 0 for r in items),
                    "max_native": max(r["total"] for r in items),
                    "max_tariff": max(
                        r["total"] + FORECAST + (0 if r["menu_paid"] else r["menu_fee"])
                        for r in items
                    ),
                    "cpu_s": round(sum(float(r["paid_cpu"]) for r in items), 4),
                    "replay_s": round(sum(float(r["replay_cpu"]) for r in items), 4),
                }
            )
            for k in BUDGETS:
                paid = [cut(curves[group, c, m], k * 1_000_000) for c in all_cases]
                cuts.append(
                    {"group": group, "mode": m, "cap_M": k, "n": n, **sumrows(paid)}
                )
            for other in POLICIES:
                if m == other:
                    continue
                differences = [contrast(data[c][m], data[c][other]) for c in all_cases]
                pairs.append(
                    {
                        "group": group,
                        "mode": m,
                        "other": other,
                        "n": n,
                        **sumrows(differences),
                        **bootstrap(
                            differences,
                            draws,
                            ("saved", "floor_change", "saved_work", "joint_gain"),
                        ),
                    }
                )
                if m == "race":
                    for c in all_cases:
                        cap = min(data[c][m]["total"], data[c][other]["total"])
                        a, b = [cut(curves[group, c, key], cap) for key in (m, other)]
                        matching.append(
                            {
                                "group": group,
                                "case": c,
                                "other": other,
                                "cap": cap,
                                **{"race_" + k: v for k, v in a.items()},
                                **{"control_" + k: v for k, v in b.items()},
                                "saved": b["price"] - a["price"],
                                "floor_change": a["floor"] - b["floor"],
                            }
                        )
    files = [root / "grade.json", Path(__file__).resolve()]
    for name, rows in [
        ("totals", summaries),
        ("pairs", pairs),
        ("frontier", cuts),
        ("matched", matching),
        ("diagnostics", diagnostics),
    ]:
        path = out / (name + ".tsv")
        save(path, rows, check)
        files.append(path)
    seal(root / "report.json", files, check)


if __name__ == "__main__":
    args = configuration().parse_args()
    run(args.archive.resolve(), args.check)
