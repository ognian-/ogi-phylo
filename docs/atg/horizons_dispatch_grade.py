"""Reconstruct every cursor decision, meter and outcome, pairing on the founder."""

import argparse
from importlib.util import module_from_spec, spec_from_file_location
from pathlib import Path

import numpy as np
from alternatives_rights import read_rows, verify_pins
from construct_panel_donors import seal
from frontier_actions import digest, ledger, read, require
from horizons_dispatch import METHODS, PERIOD
from stitches_rights import owner, save
from stitches_rights_grade import verify_call

SOURCE = Path(__file__).resolve().parents[2] / "tools/larch3_joint_replay.py"
SPEC = spec_from_file_location("joint", SOURCE)
JOINT = module_from_spec(SPEC)
SPEC.loader.exec_module(JOINT)


def audit(h, horizon, method, check):
    target = h / "dispatch"
    verify_pins(target / "native.json")
    home = h / "panel" / ("long" if horizon == "long" else "")
    table = target / horizon / (method + ".tsv")
    identifier = "01" + "0" * (2 * PERIOD[horizon])
    plans = {
        owner(r): r
        for r in read_rows(home / "schedule.tsv")
        if r["policy"] == identifier
    }
    checks = []
    for row in read_rows(table):
        folder = Path(row["folder"])
        k = owner(row)
        plan = plans[k]
        require(
            folder == target / "live" / horizon / method / k[0] / k[1], "route drift"
        )
        run = folder / "run"
        with JOINT.directory(run) as stream:
            summary, verified, _, commits, shared = JOINT.records(stream)
        check_report = read(folder / "check.stdout")
        actual = verify_call(row, row)
        require(
            int(row["spent"]) == int(plan["spent"])
            and actual["limit"] == int(plan["remaining"])
            and actual["work"] + int(plan["reserve"]) + int(row["spent"])
            == int(row["total"])
            <= int(plan["cap"]),
            "cap mismatch",
        )
        require(
            shared
            and check_report["grammar_commits"] == commits
            and check_report["proofs"] == len(verified) == int(row["proofs"])
            and bool(int(row["stopped"])) == summary["cursor_stopped"]
            and int(row["decisions"]) == summary["cursor_decisions"],
            "replay mismatch",
        )
        events = ledger(run)
        order = "".join(str(e["cursor"]) for e in events if e["event"] == "search")
        require(
            order == row["order"] and row["policy"].startswith(order), "wrong branch"
        )
        votes = [e for e in events if e["event"] == "cursor-decision"]
        controls = [e for e in events if e["event"] == "proof"]
        require(
            all(p["verify_work"] <= p["verify_allowance"] == 1000000 for p in controls),
            "proof grant",
        )
        if summary["cursor_stopped"]:
            require(
                votes[-1]["stop"]
                and votes[-1]["searches"] == len(order)
                and votes[-1]["total"] == int(row["price"]),
                "paid job after stop",
            )
        checks.append(
            {
                "horizon": horizon,
                "method": method,
                "group": k[0],
                "case": k[1],
                "order": order,
                "stopped": int(row["stopped"]),
                "decisions": len(votes),
                "switch": int(
                    len(votes) == 2
                    and not votes[-1]["stop"]
                    and votes[0]["cursor"] != votes[-1]["cursor"]
                ),
                "probe_stop": int(len(votes) == 1 and votes[0]["stop"]),
                "partial": sum(not v["complete"] for v in votes),
                "jobs": int(row["jobs"]),
                "commits": commits,
                "attempts": len(controls),
                "verified": len(verified),
                "price": actual["total"],
                "lower": int(row["floor"]),
                "total": int(row["total"]),
                "producer": int(row["producer"]),
                "proof_work": int(row["proof_work"]),
                "verify": int(row["verify"]),
                "paid_cpu": row["paid_cpu"],
                "audit_cpu": row["replay_cpu"],
                "ledger": str(run / "LEDGER.jsonl"),
                "ledger_sha": digest(run / "LEDGER.jsonl"),
                "summary_sha": digest(run / "RESULT.json"),
                "receipt": actual["receipt"],
            }
        )
    require(len(checks) == len(set(map(owner, checks))) == 80, "missing acquisition")
    save(target / horizon / (method + "-ledgers.tsv"), checks, check)
    print(
        "verified",
        horizon,
        method,
        len(checks),
        sum(r["decisions"] for r in checks),
        flush=True,
    )


def effect(horizon, group, method, baseline, rows, other):
    index = {r["case"]: r for r in other}

    def delta(k):
        return np.array([int(index[r["case"]][k]) - int(r[k]) for r in rows])

    prices = delta("price")
    work = delta("total")
    floors = -delta("lower")
    draws = np.random.default_rng(7719467).integers(len(rows), size=(5000, len(rows)))

    def interval(v):
        return np.quantile(v[draws].sum(axis=1), [0.025, 0.975])

    return {
        "horizon": horizon,
        "group": group,
        "method": method,
        "baseline": baseline,
        "n": len(rows),
        "saved": prices.sum(),
        "wins": sum(prices > 0),
        "ties": sum(prices == 0),
        "losses": sum(prices < 0),
        "low": interval(prices)[0],
        "high": interval(prices)[1],
        "work_saved": work.sum(),
        "work_low": interval(work)[0],
        "work_high": interval(work)[1],
        "lower_gain": floors.sum(),
        "lower_wins": sum(floors > 0),
        "lower_losses": sum(floors < 0),
    }


def combine(h, methods, check):
    root = h / "dispatch"
    total, summary, contrasts = [], [], []
    files = [root / "native.json", SOURCE, Path(__file__).resolve()]
    for horizon in PERIOD:
        for method in methods:
            table = root / horizon / (method + "-ledgers.tsv")
            files.extend([table, root / horizon / (method + ".tsv")])
            total.extend(read_rows(table))
        for group, n in (("base", 64), ("multi", 16)):
            table = {
                m: [
                    r
                    for r in total
                    if (r["group"], r["horizon"], r["method"]) == (group, horizon, m)
                ]
                for m in methods
            }
            for m, rows in table.items():
                require(len(rows) == n, "unmatched trial")
                sums = {
                    k: sum(int(r[k]) for r in rows)
                    for k in (
                        "price",
                        "lower",
                        "total",
                        "producer",
                        "proof_work",
                        "verify",
                        "jobs",
                        "commits",
                        "attempts",
                        "verified",
                        "decisions",
                        "stopped",
                        "probe_stop",
                        "switch",
                        "partial",
                    )
                }
                times = {
                    k: round(sum(float(r[k]) for r in rows), 3)
                    for k in ("paid_cpu", "audit_cpu")
                }
                summary.append(
                    {
                        "horizon": horizon,
                        "group": group,
                        "method": m,
                        "n": n,
                        **sums,
                        "max_work": max(int(r["total"]) for r in rows),
                        **times,
                    }
                )
            for a, b in (
                ("native_stop", "native_review"),
                ("native_review", "native_fixed"),
                ("native_stop", "native_fixed"),
                ("native_fixed_stop", "native_fixed"),
                ("native_stop", "native_fixed_stop"),
            ):
                if a in table and b in table:
                    contrasts.append(effect(horizon, group, a, b, table[a], table[b]))
    target = (
        root if len(methods) == len(METHODS) else root / ("first-" + str(len(methods)))
    )
    target.mkdir(exist_ok=True)
    require(
        len(total) == len({r["ledger"] for r in total}) == 160 * len(methods),
        "duplicate ledger",
    )
    for name, rows in (
        ("native_ledgers", total),
        ("summary", summary),
        ("effects", contrasts),
    ):
        path = target / (name + ".tsv")
        save(path, rows, check)
        files.append(path)
    path = target / "grade.json"
    seal(path, files, check or path.exists())
    print(
        digest(path),
        {
            k: sum(int(r[k]) for r in summary)
            for k in ("decisions", "verified", "attempts", "commits")
        },
    )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--horizon", choices=PERIOD)
    cli.add_argument("--method", choices=METHODS)
    cli.add_argument("--check", action="store_true")
    cli.add_argument("--first", type=int, choices=(2, 3, 4), default=4)
    cli.add_argument("--combine-only", action="store_true")
    args = cli.parse_args()
    base = args.archive.resolve()
    series = METHODS[: args.first]
    if not args.combine_only:
        for kind in series:
            for depth in PERIOD:
                if args.horizon in (None, depth) and args.method in (None, kind):
                    audit(base, depth, kind, args.check)
    if args.horizon is None and args.method is None:
        combine(base, series, args.check)
