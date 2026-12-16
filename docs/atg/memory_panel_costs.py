"""Charge each paid trial once, then show the cost to run each frozen selector separately."""

import argparse
from collections import defaultdict
from pathlib import Path

from construct_panel_donors import seal
from frontier_actions import digest, read, require, table
from memory_panel_grade import COSTS
from memory_panel_plan import MODELS
from reach_panel_runs import pin
from survive_predict import read_rows


def measure(rows, scope, name, clock, overhead):
    def total(k):
        return sum(float(row.get(k, 0)) for row in rows)

    compute, delivery, profile, fit = overhead
    return {
        "scope": scope,
        "selector": name,
        "schedule": clock,
        "n": len(rows),
        "native": int(total("work")),
        "menu_cpu": compute,
        "delivery_cpu": delivery,
        "profile_cpu": profile,
        "fit_all_cpu": fit,
        "solver_cpu": round(total("solve_cpu"), 6),
        "check_cpu": round(total("check_cpu"), 6),
        "burn_cpu": round(sum(overhead) + total("solve_cpu") + total("check_cpu"), 6),
        "solver_wall_sum": round(total("solve_wall_ns") / 1e9, 6),
        "check_wall_sum": round(total("check_wall_ns") / 1e9, 6),
        "max_process_kib": max(int(r["rss_kib"]) for r in rows),
    }


def prefixes(rows):
    for r in rows:
        meta = {}
        for op in ("solve", "check"):
            x = read(Path(r["ledger"]).parent.parent / (op + ".json"))
            require(float(x["cpu_s"]) == float(r[op + "_cpu"]), "prefix cost drift")
            meta[op + "_wall_ns"] = x["wall_ns"]
            meta["rss_kib"] = max(meta.get("rss_kib", 0), x["rss_kib"])
        yield {**r, **meta}


def main(m, check):
    root, t = m / "panel", m / "temporal"
    files = [
        root / "grade.json",
        root / "history.tsv",
        root / "selections.tsv",
        root / "snapshots.tsv",
        m / "policy/roster.tsv",
        t / "fresh/cost.json",
        t / "fresh_profiles.log",
        t / "lock.log",
        Path(__file__),
    ]
    pin(files[0])
    rows = read_rows(files[1])
    require(
        all(int(r["work"]) == sum(int(r[k]) for k in COSTS[2:]) for r in rows),
        "work decomposition",
    )
    chosen = defaultdict(list)
    for r in read_rows(files[2]):
        chosen[r["selector"], r["schedule"]].append(r)
    hold, wide = [list(prefixes(read_rows(f))) for f in files[3:5]]
    common = hold + wide
    require(len(hold) == len(wide) == 64, "common ownership")
    cost = read(files[5])
    fit = files[7].read_text().split()
    require(fit[-2] == digest(t / "lock.json"), "fit log differs")
    research = [
        cost["compute_ns"] / 1e9,
        cost["delivery_ns"] / 1e9,
        float(files[6].read_text().split()[-1]),
        float(fit[-1]),
    ]
    free = [0] * 4
    quote = research[:2] + [0] * 2
    data = [
        measure(batch, "actual", k, "", free)
        for k, batch in (("hold", hold), ("wide", wide))
    ]
    data.append(measure(rows, "actual", "branches", "", free))
    data.append(measure(common + rows, "actual", "combined", "", research))
    for (name, clock), batch in chosen.items():
        charge = quote if name == "price" else research if name in MODELS else free
        data.append(measure(common + batch, "one_policy", name, clock, charge))
    file = root / "costs.tsv"
    table(file, data, check=check or file.exists())
    seal(root / "costs.json", files + [file], check)
    print(file, len(data), digest(file), flush=True)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    main(args.archive.resolve(), args.check)
