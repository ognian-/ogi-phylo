"""Descriptive publication cuts of the paid 256M sessions, plus actual 48M reruns."""

from collections import defaultdict
from pathlib import Path

from alternatives_rights import read_rows, verify_pins
from construct_panel_donors import seal
from frontier_actions import ledger, require
from stitches_rights import CAP, collection, configuration, owner, save
from stitches_rights_run import MAIN, NATIVE

CUTS = (16, 24, 32, 40, 48, 256)


def publications(r, lower):
    """Use exactly paid turns. No partial credit before a published checkpoint."""
    prefix = int(r["spent"])
    rows = []
    cost = prefix
    for event in ledger(Path(r["folder"]) / "run"):
        kind = event["event"]
        if kind == "commit":
            cost = prefix + event["online_used"]
            price = event["total"]
            jobs = event["jobs"]
        elif kind == "proof":
            require(event["reason"] == "final", "non-terminal proof")
            cost += event["work"] + event["verify_work"]
            if event["verified"]:
                lower = max(lower, event["lower_bound"])
        else:
            continue
        if rows:
            require(cost >= rows[-1][0] and price <= rows[-1][1], "publication order")
        rows.append((cost, price, lower, jobs))
    require(
        rows[0][0] <= min(CUTS) * 1_000_000
        and cost == int(r["total"]) <= CAP
        and price == int(r["job8"]),
        "frontier",
    )
    return rows


def cut(rows, k):
    paid = [r for r in rows if r[0] <= k * 1_000_000]
    cost, price, floor, jobs = paid[-1]
    return {
        "price": price,
        "floor": floor,
        "jobs": jobs,
        "work": cost,
        "full": int(len(paid) == len(rows)),
        "complete": int(jobs == 8),
    }


def run(archive, check):
    root = archive / "rights"
    base = root / "grade"
    locks = [base / "all.json", root / "tight/rights/grade/tight.json"]
    for f in locks:
        verify_pins(f)
    trials = {(*owner(r), r["mode"]): r for r in read_rows(base / "all-trials.tsv")}
    inputs = collection(root, "opening")
    candidates = read_rows(root / "choices.tsv")
    require(
        all(int(r.get("lower") or 0) == 0 for r in candidates), "intermediate proof"
    )
    summary = defaultdict(list)
    evidence = []
    compared = []
    tight = {
        (*owner(r), r["mode"]): r
        for r in read_rows(root / "tight/rights/grade/tight-trials.tsv")
    }
    for name in ("primary", "integrated"):
        for r in read_rows(root / name / "runs.tsv"):
            g, c = key = owner(r)
            m = r["mode"]
            label = g, c, m
            initial = inputs[key]
            frontier = publications(r, int(initial["lower"] or 0))
            require(
                frontier[-1][2] == int(trials[label]["floor"]),
                "missing proof",
            )
            for k in CUTS:
                paid = cut(frontier, k)
                summary[g, m, k].append(paid)
                evidence.append({"group": g, "case": c, "mode": m, "cap_M": k, **paid})
                if k == 48 and label in tight:
                    actual = tight[label]
                    compared.append(
                        {
                            "case": c,
                            "mode": m,
                            "matched": paid["full"],
                            "jobs_delta": int(actual["jobs"]) - paid["jobs"],
                            "gain": paid["price"] - int(actual["job8"]),
                            "floor_gain": int(actual["floor"]) - paid["floor"],
                            "vs_full_gain": int(trials[label]["job8"])
                            - int(actual["job8"]),
                            "vs_full_work": int(trials[label]["total"])
                            - int(actual["total"]),
                        }
                    )
    totals = []
    for g in ("base", "multi"):
        for k in CUTS:
            for m in MAIN + NATIVE:
                items = summary[g, m, k]
                totals.append(
                    {
                        "group": g,
                        "mode": m,
                        "cap_M": k,
                        "n": len(items),
                        **{field: sum(x[field] for x in items) for field in items[0]},
                    }
                )
    require(len(compared) == 112, "tight")
    files = [Path(__file__).resolve(), *locks]
    for name, result in [
        ("commits", evidence),
        ("budget", totals),
        ("matched", compared),
    ]:
        path = base / (name + ".tsv")
        save(path, result, check)
        files.append(path)
    seal(base / "cuts.json", files, check)


if __name__ == "__main__":
    args = configuration().parse_args()
    run(args.archive.resolve(), args.check)
