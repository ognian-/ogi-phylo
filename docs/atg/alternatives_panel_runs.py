"""Pay the fixed openings and sealed counterfactual continuations under the native reserve."""

import argparse
from pathlib import Path
from unittest.mock import patch

import preserve_live as live
import preserve_reserve as reserve
from alternatives_panel_generate import OLD
from alternatives_panel_plan import ARMS, CAPS, CASES, METHODS
from construct_panel_donors import seal
from frontier_actions import digest, ledger, read, require, table
from geo_actions import affinity
from memory_panel_runs import lanes
from reach_panel_runs import pin
from survive_predict import read_rows


def choices(q):
    prices = {
        (r["case"], r["arm"]): int(r["score"])
        for r in read_rows(q / "panel/prefix.tsv")
    }
    selected = {}
    for r in read_rows(q / "race/decisions.tsv"):
        c, m, cap = r["case"], r["method"], int(r["cap"])
        key = c, m, cap
        prefix = tuple(r["prefix"].split(","))
        pair = tuple(r["continuation"].split(","))
        require(prefix == (ARMS[:1] if m == "single" else ARMS), "incorrect opening")
        rank = tuple(sorted(prefix, key=lambda a: (prices[c, a], a)))
        require(
            key not in selected
            and pair[0] == r["incumbent"] == rank[0]
            and 1 <= len(set(pair)) == len(pair) <= 2
            and set(pair).issubset(prefix)
            and r["parent"] == (pair[1] if len(pair) == 2 else ""),
            "invalid survivors",
        )
        if m in ("single", "leader", "price"):
            require(pair == rank[: 2 if m == "price" else 1], "wrong price control")
        selected[key] = prefix, pair
    require(
        set(selected) == {(c, m, k) for c in CASES for m in METHODS for k in CAPS},
        "decision coverage",
    )
    return selected


def acquire(q, spec, owner, arm, step, offset, offers, cpu, check):
    case = spec["case"]
    path = q / "panel/branches" / case
    data, current, _ = live.acquire(
        q.parent / OLD, path, owner, arm, step, offers, "complement", cpu, check
    )
    folder = Path(data["folder"])
    run = folder / "run"
    admitted = sum(
        e["reason"] == "donor" and e["accepted"]
        for e in ledger(run)
        if e["event"] == "commit"
    )
    if not offset and arm != "none":
        require(
            admitted == 2 and data["arrival"] == int(offers[case, arm]["admission"]),
            "admission",
        )
        if arm == "shared":
            require(
                digest(run / "unpaired-000000.pb")
                == offers[case, "natural"]["neutral_sha"],
                "wrong initial donor",
            )
        else:
            for i, k in enumerate(("neutral", "child")):
                require(
                    digest(run / f"donor-{i:06}.pb") == offers[case, arm][k + "_sha"],
                    "donor order",
                )
    else:
        require(
            not admitted and data["arrival"] == int(owner["admission"]),
            "extra admission",
        )
    solve, replay = (read(folder / (tag + ".json")) for tag in ("solve", "check"))
    return {
        **data,
        "segment": step,
        "offset": offset,
        "snapshot": current["snapshot"],
        "literal": current["literal"],
        "initial_pin": owner["commit"],
        "end_pin": current["commit"],
        "ledger": digest(run / "LEDGER.jsonl"),
        "accepted": admitted,
        "proof": max(int(spec["floor"] or 0), int(data["lower"] or 0)) or "",
        "solve_cpu": solve["cpu_s"],
        "check_cpu": replay["cpu_s"],
        "solve_wall_ns": solve["wall_ns"],
        "check_wall_ns": replay["wall_ns"],
        "rss_kib": max(solve["rss_kib"], replay["rss_kib"]),
    }, current


def launch(q, label, cpus, check):
    root = q / "panel"
    prefix = label == "prefix"
    files = [
        root / "registration.json",
        q / "paired/lock.json",
        q / "race/opening.json",
    ]
    if not prefix:
        files.extend([root / "prefix-start.json", q / "race/lock.json"])
    for f in files:
        pin(f)
    files.extend(
        [
            Path(__file__),
            Path(live.__file__),
            Path(reserve.__file__),
            Path(__file__).with_name("shift_policy_audit.py"),
        ]
    )
    offers = {(r["case"], r["method"]): r for r in read_rows(q / "paired/offers.tsv")}
    specs = {r["case"]: r for r in read_rows(root / "roster.tsv")}
    require(tuple(specs) == tuple(CASES), "wrong roster")
    if not prefix:
        choices(q)
        files.extend([root / "prefix.tsv", q / "race/decisions.tsv"])
        starts = {(r["case"], r["arm"]): r for r in read_rows(root / "prefix.tsv")}
    seal(root / (label + "-start.json"), files, check)

    def pay(task, cpu):
        c, a = task
        s = specs[c]
        if prefix:
            return [acquire(q, s, s, a, "step0", 0, offers, cpu, check)[0]]
        r = starts[c, a]
        owner = {
            **s,
            "admission": int(r["score"]),
            "snapshot": r["snapshot"],
            "commit": r["end_pin"],
            "literal": r["literal"],
        }
        rows = []
        for name, offset in (("step2", 2), ("tail4", 4)):
            data, owner = acquire(q, s, owner, a, name, offset, offers, cpu, check)
            rows.append(data)
        return rows

    tasks = [(c, a) for a in ARMS for c in CASES]
    with (
        patch.object(live, "call", reserve.reserve),
        patch.object(live, "audit", reserve.audit),
    ):
        rows = [row for group in lanes(tasks, cpus, pay) for row in group]
    rows.sort(key=lambda r: (r["case"], ARMS.index(r["arm"]), r["offset"]))
    path = root / (label + ".tsv")
    if not path.exists() and not check:
        tmp = path.with_suffix(".part")
        table(tmp, rows)
        tmp.rename(path)
    table(path, rows, check=True)
    print(path, len(rows), digest(path), flush=True)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("q", type=Path)
    p.add_argument("label", choices=["prefix", "suffix"])
    p.add_argument("--cpus", default="0,1,2,3")
    p.add_argument("--check", action="store_true")
    args = p.parse_args()
    launch(args.q.resolve(), args.label, affinity(args.cpus), args.check)
