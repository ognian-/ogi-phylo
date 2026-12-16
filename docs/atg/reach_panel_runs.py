"""Pay the complete physical menu after locking models and proposal files."""

import argparse
import math
import re
from collections import defaultdict
from pathlib import Path

import geo_panel as ep
from construct_panel_donors import lanes, seal
from frontier_actions import digest, read, require, table
from geo_actions import affinity
from reach_panel import CONTROLS, SEED, STUDY, install
from shift_policy_prefix import dispatch
from survive_predict import read_rows

CAP = 2_000_000_000


def menus(rows, specs):
    cases = {s["case"]: s for s in specs}
    require(
        len(cases) == len(specs) == 64
        and all(int(s["seed"]) == SEED and s["candidate_id"] == "hold" for s in specs),
        "unmatched acquisition",
    )
    seen = set()
    literals = set()
    for r in rows:
        key = r["case"], r["parent"]
        sig = r["case"], r["neutral_sha"]
        require(
            key[0] in cases
            and re.fullmatch("p[0-9]{3,}", key[1])
            and r["method"] == key[1]
            and r["status"] == "offer"
            and key not in seen
            and sig not in literals,
            "duplicate or invalid offer",
        )
        require(
            r["before"] == cases[key[0]]["admission"]
            and int(r["price"]) < int(r["before"]),
            "bad physical price",
        )
        for field in ("neutral", "child"):
            path = Path(r[field])
            require(
                path.is_absolute() and digest(path) == r[field + "_sha"],
                "changed proposal",
            )
        seen.add(key)
        literals.add(sig)
    controls = [{"case": s["case"], "parent": m} for m in CONTROLS for s in specs]
    return [(cases[r["case"]], r) for r in [*rows, *controls]]


def pin(path):
    for name, value in read(path).items():
        require(digest(Path(name)) == value, ("changed input", name))


MODELS = ("price", "context", "direct", "normalized", "spectral", "shuffle")
TARGETS = ("arrival", "search1", "search2", "search4", "utility")


def choices(rows, specs, predictions, decisions):
    """Check all per-horizon decisions against the pinned menu before seeing suffixes."""
    truth = {(r["case"], r["parent"]): int(r["price"]) for r in rows}
    keys = {(s["case"], m) for s in specs for m in MODELS}
    rows_by_policy = defaultdict(list)
    require(
        len(predictions) == len(truth) * len(MODELS)
        and {(r["case"], r["method"], r["model"]) for r in predictions}
        == {(case, parent, m) for case, parent in truth for m in MODELS},
        "missing forecast",
    )
    for x in predictions:
        require(
            all(math.isfinite(float(x[k])) for k in (*TARGETS, "work"))
            and float(x["arrival"]) == truth[x["case"], x["method"]]
            and float(x["work"]) >= 0,
            "invalid forecast",
        )
        rows_by_policy[x["case"], x["model"]].append(x)
    require(
        len(decisions) == len(keys)
        and {(r["case"], r["model"]) for r in decisions} == keys,
        "missing choice",
    )
    for d in decisions:
        options = rows_by_policy[d["case"], d["model"]]
        require(len(options) == int(d["parents"]), "missing parents")
        for t in TARGETS:
            expected = (
                min(options, key=lambda r: (float(r[t]), r["method"]))["method"]
                if options
                else "ordinary"
            )
            require(d[t] == expected, "different decision")


def forecasts(q, rows, specs):
    root = q / "spectral"
    locked = read(root / "freeze.json")
    for key in (
        "temporal/fresh/parents.tsv",
        "policy/roster.tsv",
        "spectral/plan.json",
        "panel/registration.json",
    ):
        path = q / key
        require(locked["inputs"][str(path)] == digest(path), "other forecast roster")
    ep.require_pins(root, locked["inputs"])
    ep.require_pins(ep.SOURCE, locked["code"])
    ep.require_pins(root, locked["files"])
    require(locked["seed"] == SEED, "wrong seed")
    choices(
        rows,
        specs,
        read_rows(root / "predictions.tsv"),
        read_rows(root / "decisions.tsv"),
    )


def jobs(q, check):
    root = q / "panel"
    parent = q / "temporal/fresh/parents.tsv"
    roster = q / "policy/roster.tsv"
    for path in (
        root / "registration.json",
        q / "temporal/lock.json",
        root / "start.json",
        q / "policy/prefix.json",
    ):
        pin(path)
    require(read(root / "plan.json") == STUDY, "different study")
    inputs = [
        root / "start.json",
        q / "policy/prefix.json",
        roster,
        q / "temporal/lock.json",
        parent,
        q / "spectral/freeze.json",
        install(q) / "bin/larch3",
        install(q) / "share/larch3/larch3_joint_replay.py",
        Path(__file__),
        Path(__file__).with_name("shift_policy_prefix.py"),
    ]
    rows, specs = read_rows(parent), read_rows(roster)
    tasks = menus(rows, specs)
    forecasts(q, rows, specs)
    seal(root / "launch.json", inputs, check)
    return tasks


def purchase(q, task, cpu, check, base=None):
    spec, row = task
    mode = row["parent"]
    target = (base or q / "panel/branches") / row["case"] / mode
    args = ["--paths-after", "5"]
    if mode not in CONTROLS:
        args += ["--donor", row["neutral"], "--donor", row["child"]]
    elif mode != "ordinary":
        args += ["--construct", mode, "--construct-work", str(CAP)]
    calls = dispatch(target, install(q), spec, cpu, check, args, 4)
    receipt = read(target / "check.stdout")
    run = target / "run"
    require(
        receipt["scope"] == "all_topologies"
        and receipt["best_checked"]["TOTAL"] <= int(spec["admission"])
        and receipt["observations_sha256"] == spec["alignment"]
        and receipt["reference_sha256"] == spec["reference"]
        and receipt["best_checked"]["file_sha256"] == digest(run / "witness.pb"),
        ("wrong owner", target),
    )
    return {
        "case": row["case"],
        "parent": mode,
        "ledger": digest(run / "LEDGER.jsonl"),
        "receipt": digest(target / "check.stdout"),
        "solve_cpu": calls[0]["cpu_s"],
        "check_cpu": calls[1]["cpu_s"],
        "solve_wall_ns": calls[0]["wall_ns"],
        "check_wall_ns": calls[1]["wall_ns"],
        "rss_kib": max(c["rss_kib"] for c in calls),
    }


def main(q, cpus, check):
    tasks = jobs(q, check)
    print("locked", len(tasks), digest(q / "panel/launch.json"), flush=True)
    records = lanes(tasks, cpus, lambda task, cpu: purchase(q, task, cpu, check))
    path = q / "panel/calls.tsv"
    table(path, records, check=check or path.exists())
    print(path, len(records), digest(path))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--cpus", required=True)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    main(args.archive.resolve(), affinity(args.cpus), args.check)
