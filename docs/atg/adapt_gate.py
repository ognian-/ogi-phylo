"""Audit the old joint budgets and repeat affected actions on a new build.

The inventory reads the complete tables, including actions acquired only for
evaluation. Its charges belong to the old ledgers. Every new action starts
an independent solver and an external replayer, with or without preflight.
"""

import argparse
import csv
import shutil
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

from frontier_actions import digest, invoke, ledger, native, read, require, table, write
from response_schedule import PANELS, panel_plan
from response_work import CAP, VERIFICATION, account, commands, replay

PROBLEM = "test-006/0-packed"
CONTROL = "test-000/0-graft"
HELD = {
    "oracle": "e9ba2b91f217fb21d17159abaaca4eaa1e23411355080559a563b850dd68a9a8",
    "triple": "9e083c2aeb8e0ce1e54ea3d529ffa8508628029f721839226755e617615c0547",
    "producer": "7b61c8e36cdb8fb734facf4074468f436d8d9ad9c73748a19fed2a768e936cd7",
}


def prices(folder):
    run = folder / "run"
    result = read(run / "RESULT.json")
    events = ledger(run)
    commits = [e for e in events if e["event"] == "commit"]
    receipt = read(folder / "check.stdout")
    proofs = replay(run, events, commits, result, receipt)
    meters = account(events, commits, result, proofs, CAP)
    allowed = result["settings"]["verify_work"]
    enabled = result["settings"].get("proof_preflight", False)
    floor = 257 + 6 * len(native(run / "source.pb").reference)
    used = checked = skipped = 0
    futile = []
    for e in events:
        left = min(allowed, VERIFICATION - checked)
        if e["event"] == "proof_skip" and e["stop"] == "verify_preflight":
            require(
                enabled
                and e["minimum_verify_work"] == floor
                and 0 < e["verify_allowance"] == left < floor
                and e["fresh_proof_work"] == used
                and e["fresh_verify_work"] == checked
                and "dir" not in e,
                ("invalid preflight", e),
            )
            skipped += 1
        if e["event"] != "proof":
            continue
        require(e["verify_allowance"] == left > 0, e)
        if left < floor:
            require(not enabled and not e["verified"], e)
            futile.append(e)
        if e["verified"]:
            require(e["verify_work"] >= floor, e)
        checked += e["verify_work"]
        used += e["work"] + e["guide_work"]
        require(used == e["fresh_proof_work"] and checked == e["fresh_verify_work"], e)
    return {
        "work": meters["work"],
        "production": used,
        "internal_replay": checked,
        "floor": floor,
        "attempts": len(proofs),
        "credited": receipt["proofs"],
        "preflight_skips": skipped,
        "below_floor": len(futile),
        "lost_production": sum(e["work"] for e in futile),
        "lost_replay": sum(e["verify_work"] for e in futile),
        "first_residual": VERIFICATION - proofs[0]["verify_work"],
        "score": receipt["best_checked"]["TOTAL"],
        "lower": receipt["lower_bound"],
        "upper": receipt["upper_bound"],
        "trajectory": ",".join(str(c["total"]) for c in commits),
        "witness": receipt["best_checked"]["file_sha256"],
    }


def inventory(q, output, check):
    marked = []
    archived = {}
    panels = {}
    for panel in PANELS:
        base = q / "schedule" / panel / "actions"
        require(digest(base / "held.tsv") == HELD[panel], ("historical table", panel))
        with (base / "held.tsv").open() as stream:
            jobs = list(csv.DictReader(stream, delimiter="\t"))
        require(len(jobs) == (1440 if panel == "oracle" else 384), panel)
        all_rows = {}
        for record in jobs:
            key = record["case"] + "/" + record["candidate_id"]
            row = prices(base / "held/runs" / key)
            require(
                key not in all_rows
                and row["work"] == int(record["work"])
                and row["production"] == int(record["proof_work"])
                and row["internal_replay"] == int(record["verify_work"])
                and row["attempts"] == int(record["attempts"])
                and row["score"] == int(record["score"])
                and row["lower"] == (int(record["floor"]) if record["floor"] else None)
                and row["upper"] == (int(record["upper"]) if record["upper"] else None)
                and row["credited"] == int(record["proofs"])
                and row["preflight_skips"] == 0,
                ("historical ledger", panel, key),
            )
            all_rows[key] = row
            if row["below_floor"]:
                marked.append({"panel": panel, "action": key, **row})
        panels[panel] = {
            "actions": len(all_rows),
            "affected": sum(bool(r["below_floor"]) for r in all_rows.values()),
            **{
                k: sum(r[k] for r in all_rows.values())
                for k in (
                    "work",
                    "production",
                    "attempts",
                    "credited",
                    "below_floor",
                    "lost_production",
                    "lost_replay",
                )
            },
        }
        archived[panel] = all_rows
    table(output / "affected.tsv", marked, check)
    return panels, archived


def compare(output, plan, key, case, preflight, cpu, check):
    folder = output / case / key / ("on" if preflight else "off")
    solve, replay_cmd = commands(folder, plan, key, CAP)
    if case == "residual":
        solve += ["--verify-work", str(VERIFICATION - 3)]
    if preflight:
        solve.append("--proof-preflight")
    if not check:
        folder.mkdir(parents=True)
        invoke(folder, solve, cpu, "solve", (0, 3))
        invoke(folder, replay_cmd, cpu, "check", (0,))
    solver = read(folder / "solve.json")
    external = read(folder / "check.json")
    require(
        solver["returncode"] in (0, 3)
        and solver["argv"][-len(solve) :] == solve
        and external["returncode"] == 0
        and external["argv"][-5:] == replay_cmd[-5:],
        ("unexpected process", folder),
    )
    job = plan["jobs"][key]
    for i, src in enumerate([*job["prefix"], *job["actions"], job["next"]]):
        copy = "source.pb" if i == 0 else f"donor-{i - 1:06}.pb"
        require(digest(folder / "run" / copy) == plan["pins"][src], ("input", folder))
    cfg = read(folder / "run/RESULT.json")["settings"]
    require(
        cfg.get("proof_preflight", False) == preflight
        and cfg["verify_total_work"] == VERIFICATION,
        ("settings", folder),
    )
    return prices(folder)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--cpus", default="6")
    parser.add_argument(
        "--extend",
        action="store_true",
        help="repeat affected primary and second-producer actions instead",
    )
    group = parser.add_mutually_exclusive_group(required=True)
    group.add_argument("--binary", type=Path)
    group.add_argument("--check", action="store_true")
    args = parser.parse_args()
    q, out = args.archive.resolve(), args.output.resolve()
    if not args.check:
        out.mkdir(parents=True)
        shutil.copy2(args.binary, out / "larch3")
        shutil.copy2(
            Path(__file__).resolve().parents[2] / "tools/larch3_joint_replay.py", out
        )
    plans = {k: panel_plan(q, k) for k in PANELS}
    pins = {}
    for kind, name in (("exe", "larch3"), ("helper", "larch3_joint_replay.py")):
        path = out / name
        pins[name] = digest(path)
        for plan in plans.values():
            plan[kind] = str(path)
            plan["pins"][str(path)] = pins[name]
    panels, archived = inventory(q, out, args.check)
    if args.extend:
        trials = [
            (p, p, k)
            for p in ("oracle", "producer")
            for k, r in archived[p].items()
            if r["below_floor"]
        ]
    else:
        trials = [
            ("original", "triple", k)
            for k, r in archived["triple"].items()
            if r["below_floor"] or k == CONTROL
        ]
        trials.append(("residual", "triple", PROBLEM))
    cpus = list(map(int, args.cpus.split(",")))
    rows = [None] * (len(trials) * 2)

    def lane(i):
        for index in range(i, len(trials), len(cpus)):
            case, panel, key = trials[index]
            for j, on in enumerate([True, False] if index % 2 else [False, True]):
                result = compare(out, plans[panel], key, case, on, cpus[i], args.check)
                rows[2 * index + j] = {
                    "case": case,
                    "action": key,
                    "enabled": int(on),
                    **result,
                }

    with ThreadPoolExecutor(max_workers=len(cpus)) as pool:
        list(pool.map(lane, range(len(cpus))))
    table(out / "pairs.tsv", rows, args.check)
    for index, (case, panel, key) in enumerate(trials):
        for result in rows[2 * index : 2 * index + 2]:
            for name in (
                "score",
                "lower",
                "upper",
                "trajectory",
                "witness",
                "credited",
            ):
                require(
                    result[name] == archived[panel][key][name],
                    ("changed outcome", case, key, name),
                )
    pairs = {}
    for case in sorted({k for k, _, _ in trials}):
        pairs[case] = {}
        for on in (0, 1):
            selected = [r for r in rows if r["case"] == case and r["enabled"] == on]
            pairs[case]["on" if on else "off"] = {
                "actions": len(selected),
                **{
                    k: sum(r[k] for r in selected)
                    for k in (
                        "work",
                        "production",
                        "internal_replay",
                        "attempts",
                        "credited",
                        "below_floor",
                        "preflight_skips",
                        "lost_production",
                    )
                },
            }
    summary = {"archive": panels, "fresh": pairs, "sha256": pins}
    if not args.check:
        write(out / "summary.json", summary)
    require(read(out / "summary.json") == summary, "changed summary")
    print(summary)


if __name__ == "__main__":
    main()
