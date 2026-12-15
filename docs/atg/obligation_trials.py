"""Generate and run the paired proof allocation study on fresh inputs.

python3 -B docs/atg/obligation_trials.py STUDY --install INSTALL --workers 9
python3 -B docs/atg/obligation_report.py STUDY REPORT

Use --pilot with a separate destination and the earlier release to test the
six search controls on two disjoint founders without lifetime proof caps.
"""

import argparse
import json
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

from directed_trials import (
    ACCESS_WORK,
    AUGMENT,
    CAP,
    CHARGES,
    FIRST,
    SETTINGS,
    digest,
    generate,
    invoke,
    jobs,
    options,
    read,
    save,
    tools,
)

OFFSET = 1_211_382
PROOF = 30_000_000
VERIFY = 7_500_000
PRIORITY = ("obligation-shuffle", "obligation")
ARMS = (
    "slots",
    "exchange",
    "slots-observe",
    "exchange-observe",
    "slots-single",
    "exchange-single",
    *PRIORITY,
)
ACCESS = (
    "--access-work",
    str(ACCESS_WORK),
    "--access-panel",
    "40",
    "--access-rounds",
    "1",
    "--access-request-only",
    "--access-screen",
)


def policy(arm, pilot):
    args = options("slots" if arm.startswith("slots") else "exchange")
    if arm not in ARMS[:2]:
        args.extend(ACCESS)
        if not arm.endswith("observe"):
            args.extend(["--post-request", "single"])
    if arm in PRIORITY:
        args.extend(["--proof-priority", arm])
    if not pilot:
        args.extend(
            ["--proof-total-work", str(PROOF), "--verify-total-work", str(VERIFY)]
        )
    return args


def protocol(install, pilot):
    offset = OFFSET + (600 if pilot else 0)
    cases = [
        f"obligation{f}-{i:03d}" for i in range(1 if pilot else 30) for f in (5, 7)
    ]
    arms = ARMS[:-2] if pilot else ARMS
    return {
        "pilot": pilot,
        "first": FIRST + offset,
        "augment": AUGMENT + offset,
        "tools": tools(install),
        "cases": cases,
        "arms": list(arms),
        "settings": SETTINGS,
        "options": {a: policy(a, pilot) for a in arms},
        "sources": {
            name: digest(Path(__file__).with_name(name))
            for name in (
                "obligation_trials.py",
                "directed_trials.py",
                "expand_generated.py",
                "route_trials.py",
                "rank_trials.py",
            )
        },
    }


def prepare(folder, install, pilot):
    plan = protocol(install, pilot)
    if not (folder / "PLAN.json").exists():
        pins = {}
        for i, c in enumerate(plan["cases"]):
            generate(folder / "inputs" / c, plan["first"] - FIRST + i // 2, bool(i % 2))
            for j in range(3):
                rel = f"inputs/{c}/{j}.pb"
                pins[rel] = digest(folder / rel)
        if len(set(pins.values())) != len(pins):
            raise ValueError("duplicate observation")
        save(folder / "PLAN.json", {**plan, "pins": pins})
    return validate(folder, plan)


def validate(folder, plan=None):
    lock = read(folder / "PLAN.json")
    if plan is None:
        plan = protocol(Path(lock["tools"]["exe"]).parents[1], lock["pilot"])
    if lock != {
        **plan,
        "pins": {
            f"inputs/{c}/{k}.pb": digest(folder / "inputs" / c / f"{k}.pb")
            for c in plan["cases"]
            for k in range(3)
        },
    }:
        raise ValueError("changed inputs, build or driver")
    return lock


def commands(folder, plan, case, arm):
    src = folder / "inputs" / case
    path = folder / "runs" / case / arm
    pins = plan["tools"]
    cmd = [
        pins["exe"],
        "joint",
        "--shared-grammar",
        "--source",
        str(src / "0.pb"),
        "--donor",
        str(src / "1.pb"),
        "--donor",
        str(src / "2.pb"),
        "--out",
        str(path),
        *SETTINGS,
        *plan["options"][arm],
    ]
    check = [sys.executable, "-B", pins["helper"], str(path), "--larch3", pins["exe"]]
    return path, cmd, check


def ledger(events, r, path, pilot):
    """Charge failed and successful calls, including unverified proof attempts."""
    arm = path.name
    route = -1
    balance = CAP
    spent = verified = skips = 0
    called = published = 0
    asked = False
    for e in events:
        k = e["event"]
        if k == "proof":
            if not pilot and (
                e["proof_allowance"] != min(r["settings"]["proof_work"], PROOF - spent)
                or e["guide_allowance"] != PROOF - spent - e["work"]
                or e["verify_allowance"]
                != min(r["settings"]["verify_work"], VERIFY - verified)
            ):
                raise ValueError((path, "proof allowance", e))
            spent += e["work"] + e["guide_work"]
            verified += e["verify_work"]
            if not pilot and (
                e["fresh_proof_work"] != spent
                or e["fresh_verify_work"] != verified
                or e["work"] > e["proof_allowance"]
                or e["guide_work"] > e["guide_allowance"]
                or e["verify_work"] > e["verify_allowance"]
                or spent > PROOF
                or verified > VERIFY
            ):
                raise ValueError((path, "proof budget", e))
        elif k == "proof_skip":
            skips += 1
            if (
                pilot
                or e["fresh_proof_work"] != spent
                or e["fresh_verify_work"] != verified
                or (spent < PROOF and verified < VERIFY)
                or e["stop"]
                != ("proof_total_work" if spent == PROOF else "verify_total_work")
            ):
                raise ValueError((path, "skip", e))
        elif k in CHARGES:
            if k == "route":
                route += 1
                if e["id"] != route or e["budget"] != balance:
                    raise ValueError((path, "route", e))
            elif k == "access":
                called += 1
                if (
                    arm in ARMS[:2]
                    or called != 1
                    or not asked
                    or e["stage"] != "request"
                    or route
                    or e["round"]
                    or not e["screened"]
                    or e["prior"]
                    or e["mode"] != r["settings"].get("post_request", "observe")
                    or e["allowance"] != min(ACCESS_WORK, balance)
                    or e["work"] > e["allowance"]
                    or e["remaining"] != balance - e["work"]
                ):
                    raise ValueError((path, "access timing", e))
                if e["complete"]:
                    trace = read(path / e["trace"])
                    curve = trace["envelope"]["curve"]
                    if (
                        curve != e["curve"]
                        or not curve[0] >= curve[1] >= curve[2]
                        or bool(trace["selected"]) != e["eligible"]
                    ):
                        raise ValueError((path, "curve", e))
                if e["eligible"]:
                    published += 1
                    if not (
                        e["verified"]
                        and e["complete"]
                        and e["mode"] == "single"
                        and e["total"]
                        == curve[1]
                        == trace["selected"]["total"]
                        < e["incumbent"]
                    ):
                        raise ValueError((path, "repair", e))
            elif e["route"] != route or e["allowance"] != balance:
                raise ValueError((path, "charge", e))
            if k == "request" and route == 0:
                asked = True
            if not 0 <= e["work"] <= balance:
                raise ValueError((path, "over cap", e))
            balance -= e["work"]
    if (
        r["routes"] != 1 + route
        or r["route_work"] != CAP - balance
        or r["route_remaining"] != balance
        or r.get("access_calls", 0) != called
        or r.get("post_repairs", 0) != published
        or any(
            sum(e["work"] for e in events if e["event"] == k) != r.get(v + "_work", 0)
            for k, v in CHARGES.items()
        )
    ):
        raise ValueError(f"unmatched route spend {path}")
    if not pilot and (
        r["fresh_proof_work"],
        r["fresh_verify_work"],
        r["proof_skips"],
    ) != (spent, verified, skips):
        raise ValueError(f"unmatched proof spend {path}")


def receipt(folder, plan, case, arm):
    path, cmd, check = commands(folder, plan, case, arm)
    solved, replayed = (read(path / name) for name in ("solve.json", "check.json"))
    if (
        read(path / "argv.json") != cmd
        or solved["argv"] != cmd
        or solved["returncode"] not in (0, 3)
        or replayed["argv"][1:] != check[1:]
        or replayed["returncode"]
    ):
        raise ValueError(f"command {path}")
    r = read(path / "RESULT.json")
    proof = read(path / "replay.json")
    events = [
        json.loads(line) for line in (path / "LEDGER.jsonl").read_text().splitlines()
    ]
    if (
        any(
            r[k] != proof[k]
            for k in (
                "lower_bound",
                "upper_bound",
                "gap",
                "status",
                "globally_optimal",
                "grammar",
                "observations_sha256",
                "reference_sha256",
            )
        )
        or any(
            r["best_checked"][k] != proof["best_checked"][k]
            for k in ("TOTAL", "actual_UA", "literal_sha256")
        )
        or proof["proofs"] != len(r["proofs"])
        or proof["proofs"] != len(proof["evidence"])
        or not r["lower_bound"] <= r["best_checked"]["TOTAL"]
        or r["upper_bound"] - r["lower_bound"] != r["gap"]
        or r["pending"]
        or not r["globally_optimal"]
        and (r["searches"] != 4 or r["stop"] != "round_limit")
    ):
        raise ValueError(f"unverified or truncated {path}")
    for e, p in zip(
        (e for e in events if e["event"] == "proof" and e["verified"]),
        proof["evidence"],
        strict=True,
    ):
        if any(e[k] != p[k] for k in ("dir", "snapshot", "lower_bound", "upper_bound")):
            raise ValueError(f"proof timeline {path}")
    expected = {"shared_grammar": True}
    args = iter([*SETTINGS, *plan["options"][arm]])
    for key in args:
        v = (
            "True"
            if key in ("--access-screen", "--access-request-only")
            else next(args)
        )
        expected[key[2:].replace("-", "_")] = (
            True if v == "True" else int(v) if v.isdigit() else v
        )
    if any(r["settings"].get(k) != v for k, v in expected.items()):
        raise ValueError(f"policy {path}")
    ledger(events, r, path, plan["pilot"])
    return r, events, solved, replayed


def trial(folder, plan, job):
    path, cmd, check = commands(folder, plan, *job)
    path.parent.mkdir(parents=True, exist_ok=True)
    if not path.exists():
        _, stats = invoke(cmd, (0, 3))
        save(path / "argv.json", cmd)
        save(path / "solve.json", stats)
    if not (path / "replay.json").exists():
        data, stats = invoke(check, (0,))
        save(path / "check.json", stats)
        save(path / "replay.json", json.loads(data))
    receipt(folder, plan, *job)
    return job


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path)
    parser.add_argument("--install", required=True, type=Path)
    parser.add_argument("--workers", type=int, default=9)
    parser.add_argument("--pilot", action="store_true")
    args = parser.parse_args()
    folder = args.folder.resolve()
    plan = prepare(folder, args.install.resolve(), args.pilot)
    pool = ThreadPoolExecutor(args.workers)
    try:
        for i, job in enumerate(
            pool.map(
                lambda j: trial(folder, plan, j), jobs(plan["cases"], plan["arms"])
            ),
            1,
        ):
            print(i, *job, flush=True)
    finally:
        pool.shutdown(cancel_futures=True)
    validate(folder)


if __name__ == "__main__":
    main()
