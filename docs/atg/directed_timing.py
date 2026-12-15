"""Paid request-only ablation on the locked directed cohort.

directed_timing.py STUDY TIMING --install INSTALL --workers 8
Repeat with --report-only after the original controls have completed. Compare
within the new binary first. Earlier baselines are cross-build references.
Savings are control minus treatment. Work is native route spend, with proof,
replay and elapsed costs reported separately. This cohort is already observed.
"""

import argparse
import json
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

from directed_report import write
from directed_trials import (
    ACCESS_WORK,
    CAP,
    CHARGES,
    SETTINGS,
    digest,
    invoke,
    jobs,
    options,
    read,
    receipt,
    save,
    tools,
    validate,
)

ARMS = ("request-observe", "request-single", "request-screen")
CONTROL = (
    "slots",
    "observe",
    "single",
    "new",
    "screened",
    "pair",
    "exchange",
    "context",
    "parent9",
    "positive",
)


def args_for(arm):
    return [
        *options("observe" if arm == ARMS[0] else "single"),
        "--access-request-only",
        *(["--access-screen"] if arm == ARMS[2] else []),
    ]


def audit(path):
    r = read(path / "RESULT.json")
    proof = read(path / "replay.json")
    events = [json.loads(s) for s in (path / "LEDGER.jsonl").read_text().splitlines()]
    if (
        any(
            proof[k] != r[k]
            for k in (
                "lower_bound",
                "upper_bound",
                "gap",
                "status",
                "grammar",
                "observations_sha256",
                "reference_sha256",
                "globally_optimal",
            )
        )
        or any(
            proof["best_checked"][k] != r["best_checked"][k]
            for k in ("TOTAL", "actual_UA", "literal_sha256")
        )
        or proof["proofs"] != len(r["proofs"])
        or r["searches"] != 4
        or r["pending"]
    ):
        raise ValueError(f"unverified {path}")
    for e, p in zip(
        (e for e in events if e["event"] == "proof" and e["verified"]),
        proof["evidence"],
        strict=True,
    ):
        if any(e[k] != p[k] for k in ("dir", "snapshot", "lower_bound", "upper_bound")):
            raise ValueError(f"proof timeline {path}")
    settings = r["settings"]
    mode = "observe" if path.name == ARMS[0] else "single"
    screen = path.name == ARMS[2]
    if (
        not settings["access_request_only"]
        or settings["access_rounds"] != 1
        or settings["access_work"] != ACCESS_WORK
        or settings["access_panel"] != 40
        or settings["access_screen"] != screen
        or settings["route_work"] != CAP
        or settings["neutral_mode"] != "slots"
        or settings.get("post_request", "observe") != mode
    ):
        raise ValueError(f"incorrect timing policy {path}")
    funds = CAP
    route = -1
    asked = False
    calls = []
    for e in events:
        k = e["event"]
        if k not in CHARGES:
            continue
        if k == "route":
            route += 1
            if e["budget"] != funds or e["id"] != route:
                raise ValueError(f"budget {path}")
        elif k == "access":
            if (
                calls
                or not asked
                or e["round"] != 0
                or route != 0
                or e["stage"] != "request"
                or e["mode"] != mode
                or e["screened"] != screen
                or e["prior"]
                or e["allowance"] != min(ACCESS_WORK, funds)
                or e["work"] > e["allowance"]
                or e["remaining"] != funds - e["work"]
            ):
                raise ValueError(f"timing {path}")
            if (
                e["complete"]
                and read(path / e["trace"])["envelope"]["curve"] != e["curve"]
            ):
                raise ValueError(f"quote {path}")
            calls.append(e)
        elif e["route"] != route or e["allowance"] != funds:
            raise ValueError(f"allowance {path}")
        if k == "request" and route == 0:
            asked = True
        if not 0 <= e["work"] <= funds:
            raise ValueError(f"overspent {path}")
        funds -= e["work"]
    if (
        r["route_work"] != CAP - funds
        or r["route_remaining"] != funds
        or r["access_calls"] != len(calls)
        or r["post_repairs"] != sum(e["eligible"] for e in calls)
        or any(
            sum(e["work"] for e in events if e["event"] == k) != r.get(v + "_work", 0)
            for k, v in CHARGES.items()
        )
    ):
        raise ValueError(f"charges {path}")
    return r, events


def run(study, out, pins, job):
    case, arm = job
    src = study / "inputs" / case
    path = out / "runs" / case / arm
    path.parent.mkdir(parents=True, exist_ok=True)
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
        *args_for(arm),
    ]
    if not path.exists():
        _, stats = invoke(cmd, (0, 3))
        save(path / "solve.json", stats)
        save(path / "argv.json", cmd)
    if read(path / "argv.json") != cmd or read(path / "solve.json")["argv"] != cmd:
        raise ValueError(f"command {path}")
    check = [sys.executable, "-B", pins["helper"], str(path), "--larch3", pins["exe"]]
    if not (path / "replay.json").exists():
        data, stats = invoke(check, (0,))
        save(path / "check.json", stats)
        save(path / "replay.json", json.loads(data))
    if read(path / "check.json")["argv"] != check:
        raise ValueError(f"replay {path}")
    audit(path)
    return job


def row(root, case, arm):
    path = root / "runs" / case / arm
    r, events = (audit if arm in ARMS else receipt)(path)

    def first(k, **filters):
        return next(
            (
                e
                for e in events
                if e["event"] == k
                and all(e.get(key) == v for key, v in filters.items())
            ),
            {},
        )

    call = first("access", stage="request")
    post = first("commit", reason="post_request")
    req = first("commit", reason="request", request=0)
    if post and (
        not call.get("verified")
        or not call["eligible"]
        or post["total"] > call["total"]
        or call["total"] >= call["incumbent"]
    ):
        raise ValueError(f"invalid admission {path}")
    search = first("search")
    proof = [e for e in events if e["event"] == "proof"]
    return {
        "case": case,
        "arm": arm,
        "obs": r["observations_sha256"],
        "request_source": req.get("source_sha256"),
        "request": req.get("total"),
        "called": int(bool(call)),
        "complete": int(call.get("complete", False)),
        "accepted": int(post.get("accepted", False)),
        "post_gain": call["incumbent"] - post["total"] if post else 0,
        "start": search["start_total"],
        "search_1": search["total"],
        "total": r["best_checked"]["TOTAL"],
        "floor": r["lower_bound"],
        "upper": r["upper_bound"],
        "gap": r["gap"],
        "work": r["route_work"],
        "capped": int(r["route_work"] == CAP),
        "access_work": r.get("access_work", 0),
        "request_access_work": call.get("work", 0),
        "proofs": len(r["proofs"]),
        "proof_work": sum(e["work"] for e in proof),
        "verify_work": sum(e["verify_work"] for e in proof),
        "wall_ns": r["wall_ns"],
        "solve_cpu": read(path / "solve.json")["cpu_s"],
        "replay_cpu": read(path / "check.json")["cpu_s"],
    }


def report(study, out, cases):
    arms = (*CONTROL, *ARMS)
    data = {a: [row(out if a in ARMS else study, c, a) for c in cases] for a in arms}
    totals = []
    contrasts = []
    for a, rows in data.items():
        total = {
            k: sum(r[k] for r in rows)
            for k in rows[0]
            if k not in ("case", "arm", "obs", "request_source", "request")
        }
        totals.append(
            {
                "arm": a,
                "n": len(rows),
                **total,
                "priced": total["gap"] + 0.2 * total["work"] / 1e6,
            }
        )
        if a not in ARMS:
            continue
        for b in arms[: arms.index(a)]:
            paired = list(zip(rows, data[b], strict=True))
            if any(x["obs"] != y["obs"] for x, y in paired):
                raise ValueError("unmatched founders")
            delta = [y["gap"] - x["gap"] for x, y in paired]
            saved = sum(y["work"] - x["work"] for x, y in paired)
            contrasts.append(
                {
                    "arm": a,
                    "reference": b,
                    "n": len(rows),
                    "matched_request": sum(
                        x["request_source"] is not None
                        and x["request_source"] == y["request_source"]
                        for x, y in paired
                    ),
                    "wins": sum(d > 0 for d in delta),
                    "ties": delta.count(0),
                    "losses": sum(d < 0 for d in delta),
                    "gained": sum(max(d, 0) for d in delta),
                    "lost": sum(max(-d, 0) for d in delta),
                    "gap_saved": sum(delta),
                    "work_saved": saved,
                    "priced_saved": sum(delta) + 0.2 * saved / 1e6,
                    "loo_min": sum(delta) - max(delta),
                    "loo_max": sum(delta) - min(delta),
                }
            )
    write(out / "runs.tsv", (r for rows in data.values() for r in rows))
    write(out / "totals.tsv", totals)
    write(out / "contrasts.tsv", contrasts)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("study", type=Path)
    parser.add_argument("out", type=Path)
    parser.add_argument("--install", type=Path, required=True)
    parser.add_argument("--workers", type=int, default=8)
    parser.add_argument("--report-only", action="store_true")
    args = parser.parse_args()
    study, out = args.study.resolve(), args.out.resolve()
    out.mkdir(parents=True, exist_ok=True)
    old = read(study / "run.json")
    cases = old["cases"]
    if (
        cases != validate(study)["cases"]
        or old["plan"] != digest(study / "PLAN.json")
        or len(cases) != 60
    ):
        raise ValueError("expected locked cohort")
    pins = tools(args.install.resolve())
    lock = {
        "cases": cases,
        "tools": pins,
        "prior": digest(study / "run.json"),
        "driver": digest(Path(__file__)),
        "arms": {arm: args_for(arm) for arm in ARMS},
    }
    if not (out / "PLAN.json").exists():
        save(out / "PLAN.json", lock)
    if read(out / "PLAN.json") != lock:
        raise ValueError("changed plan")
    if not args.report_only:
        with ThreadPoolExecutor(args.workers) as pool:
            for i, job in enumerate(
                pool.map(lambda job: run(study, out, pins, job), jobs(cases, ARMS)), 1
            ):
                print(i, *job, flush=True)
    if tools(args.install.resolve()) != pins:
        raise ValueError("binary changed")
    if all(
        (study / "runs" / c / a / "replay.json").exists()
        for c in cases
        for a in CONTROL
    ):
        report(study, out, cases)
    else:
        print(
            "Original study still running. Repeat with --report-only after completion."
        )


if __name__ == "__main__":
    main()
