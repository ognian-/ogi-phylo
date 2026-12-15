"""Measure screened singleton reuse over changing owner graphs.

python3 -B docs/atg/realize_screen.py prepare STUDY --prior FRONTIER
python3 -B docs/atg/realize_screen.py run STUDY --install INSTALL --workers 3
python3 -B docs/atg/realize_screen.py grade STUDY
python3 -B docs/atg/realize_screen.py boundary STUDY --workers 3

All arms trigger on the same post-request barrier. Lifetime and per-call
allowances are identical within a comparison. The generous stratum checks
price and witness equivalence, the tight stratum counts complete calls under
pressure. An incomplete quote never supplies a price or a negative label.
"""

import argparse
import json
import random
import shutil
import sys
from concurrent.futures import ThreadPoolExecutor
from hashlib import sha256
from itertools import combinations
from pathlib import Path

import frontier_trials as fixtures
from directed_oracle import Exact, winner_tree
from directed_report import write
from directed_trials import CHARGES, digest, invoke, read, save, tools
from expand_generated import load_fixture

MODES = {
    "pairs": [],
    "single": ["--access-singleton"],
    "reuse": ["--access-incremental"],
}
MISSES = {"zero": (67, 65), "loss7-022": (699, 685)}
STRESS = ["loss5-007", "loss7-014"]
NATURAL = ["d6", "d10"]
TRAJECTORIES = [
    *MISSES,
    *STRESS,
    *(f"test-{i:03d}" for i in range(6)),
    *(f"nest-{i:03d}" for i in range(6)),
    *NATURAL,
]
TIGHT = {
    "zero": 75_000,
    "loss7-022": 640_000,
    "test-000": 1_000_000,
    "test-001": 1_000_000,
    "test-002": 3_000_000,
    "nest-002": 3_000_000,
    "nest-005": 1_000_000,
}
SEED = 799403361
ROUTE = 300_000_000


def require(test, *args):
    if not test:
        raise ValueError(args)


def populate(dest, c, fr):
    folder = dest / "inputs" / c
    folder.mkdir(parents=True)
    if c == "zero":
        from access import request_fixture
        from root_expand import write_inputs

        write_inputs(folder, request_fixture())
    elif c.startswith("nest-"):
        j = int(c[-3:])
        x = fixtures.data(f"dense-{j:03d}")
        for i, (r, bits) in enumerate(((0, 0), (1, 255), (0, 0x55), (1, 0xA6))):
            t = fixtures.tree(x, r, bits)
            if j % 3 != 2:
                width = 2 if j % 3 == 0 else 4
                t = tuple(t[a : a + width] for a in range(0, 8, width)) + t[8:]
            load_fixture(
                folder / f"{i}.pb",
                x["reference"].encode(),
                {k: v.encode() for k, v in x["leaves"].items()},
                [t],
            )
    elif c in NATURAL:
        plan = read(fr / "natural/PLAN.json")
        cmd = read(fr / "natural/runs" / c / "reserve/solve.json")["argv"]
        raw = Path(cmd[cmd.index("--source") + 1])
        require(digest(raw) == plan["pins"][str(raw)], raw)
        shutil.copyfile(raw, folder / "0.pb")
    else:
        source = (
            fr
            / ("temporal/native" if c.startswith("test-") else "loss-study/inputs")
            / c
        )
        for f in source.glob("*.pb"):
            shutil.copyfile(f, folder / f.name)


def options(c, cap):
    if c == "zero":
        budget = ["--proof-work", "1000000", "--request-work", "2000000"]
    elif c in NATURAL:
        budget = [
            "--proof-work",
            "20000000",
            "--proof-total-work",
            "85000000",
            "--verify-work",
            "1000000000",
            "--verify-total-work",
            "160000000",
            "--proof-reserve",
            "--proof-compact",
        ]
    else:
        budget = [
            "--proof-work",
            "5000000",
            "--proof-total-work",
            "30000000",
            "--verify-total-work",
            "7500000",
            "--proof-reserve",
        ]
    return [
        "--seconds",
        "150",
        "--rounds",
        "6",
        "--search-seconds",
        "16",
        "--slice-jobs",
        "1",
        "--seed",
        str(SEED),
        "--proof-candidates",
        "0",
        "--route",
        "exchange",
        "--route-work",
        str(ROUTE),
        "--access-screen",
        "--access-request-only",
        "--post-request",
        "single",
        "--access-panel",
        "40",
        "--access-work",
        str(cap),
        *budget,
    ]


def design(dest, prior):
    if not (dest / "DESIGN.json").exists():
        for c in TRAJECTORIES:
            populate(dest, c, prior)
    return {
        "prior": str(prior),
        "modes": MODES,
        "arms": {
            f"{group}/{c}": options(c, cap)
            for group, cases in (
                ("ample", dict.fromkeys(TRAJECTORIES, 30_000_000)),
                ("tight", TIGHT),
            )
            for c, cap in cases.items()
        },
        "pins": {
            str(p.relative_to(dest)): digest(p)
            for p in sorted((dest / "inputs").glob("*/*.pb"))
        },
        "piloted": "Cold feasibility and cap placement on earlier build. Cases are diagnostic, not population samples.",
        "comparison": "Reuse versus cold singletons isolates caching. Compare cold pairs separately after projecting to degree one.",
    }


def command(dest, plan, key, mode):
    c = key.split("/")[1]
    inputs = sorted((dest / "inputs" / c).glob("*.pb"))
    out = dest / "runs" / key / mode
    t = plan["tools"]
    argv = [
        t["exe"],
        "joint",
        "--shared-grammar",
        "--source",
        str(inputs[0]),
        *[p for j in inputs[1:] for p in ["--donor", str(j)]],
        "--out",
        str(out),
        *plan["arms"][key],
        *plan["modes"][mode],
    ]
    return (
        out,
        argv,
        [sys.executable, "-B", t["helper"], str(out), "--larch3", t["exe"]],
    )


def execute(dest, plan, job):
    out, cmd, check = command(dest, plan, *job)
    out.parent.mkdir(parents=True, exist_ok=True)
    if not out.exists():
        _, stats = invoke(cmd, (0, 3))
        save(out / "solve.json", stats)
    if not (out / "replay.json").exists():
        reply, stats = invoke(check, (0,))
        save(out / "check.json", stats)
        save(out / "replay.json", json.loads(reply))
    return job


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("stage", choices=["prepare", "run", "grade", "boundary"])
    parser.add_argument("folder", type=Path)
    parser.add_argument("--prior", type=Path)
    parser.add_argument("--install", type=Path)
    parser.add_argument("--workers", type=int, default=3)
    args = parser.parse_args()
    dest = args.folder.resolve()
    lock = dest / "DESIGN.json"
    if args.stage == "prepare":
        if not args.prior:
            parser.error("--prior required")
        p = design(dest, args.prior.resolve())
        if not lock.exists():
            save(lock, p)
        require(read(lock) == p, "design")
        print(digest(lock))
        return
    p = read(lock)
    require(design(dest, Path(p["prior"])) == p, "input or flag drift")
    plan = dest / "PLAN.json"
    if args.stage == "boundary":
        parent = read(plan)
        p = {
            "parent": digest(plan),
            "modes": MODES,
            "tools": parent["tools"],
            "arms": {},
            "scope": "Post hoc. Whole trajectories at the measured first-call costs.",
        }
        extra = dest / "boundary"
        for case in MISSES:
            target = extra / "inputs" / case
            if not target.exists():
                shutil.copytree(dest / "inputs" / case, target)
            for f in target.glob("*.pb"):
                require(digest(f) == parent["pins"][str(f.relative_to(extra))], f)
            for mode in ("single", "reuse"):
                ledger = dest / "runs/ample" / case / mode / "LEDGER.jsonl"
                first = next(
                    e
                    for e in map(json.loads, ledger.read_text().splitlines())
                    if e["event"] == "access"
                )
                p["arms"][mode + "/" + case] = options(case, first["work"])
        dest = extra
        plan = dest / "PLAN.json"
    if args.stage in ("run", "boundary"):
        if args.stage == "run":
            if not args.install:
                parser.error("--install required")
            p.update(tools=tools(args.install.resolve()), design=digest(lock))
        if not plan.exists():
            save(plan, p)
        require(read(plan) == p, "native pins")
        jobs = []
        for key in p["arms"]:
            modes = list(MODES)
            random.Random(f"{key}/{SEED}").shuffle(modes)
            jobs.extend((key, mode) for mode in modes)
        with ThreadPoolExecutor(args.workers) as pool:
            for i, j in enumerate(pool.map(lambda j: execute(dest, p, j), jobs), 1):
                print(i, *j, flush=True)
        if args.stage == "boundary":
            grade(dest, p)
    else:
        p = read(plan)
        require(p["design"] == digest(lock), "plan")
        grade(dest, p)
    require(
        tools(Path(p["tools"]["exe"]).parents[1]) == p["tools"],
        "changed binary or helper",
    )


def pin(obj):
    return sha256(
        json.dumps(obj, sort_keys=True, separators=(",", ":")).encode()
    ).hexdigest()


def projection(trace, singleton):
    """The entire reported singleton observation, including masked values."""
    source = {
        k: v for k, v in trace.items() if k not in ("incremental", "singleton", "cache")
    }
    for k in ("work", "inside", "outside"):
        source["screen"].pop(k)
    for row in [source["envelope"], *source["roots"]]:
        if singleton:
            require(not row["pairs"] and not row["priced"], "priced pair")
        row.pop("pairs")
        row.pop("priced")
        for key in ("curve", "supports", "winners", "ties", "margin"):
            if key in row:
                require(len(row[key]) == (2 if singleton else 3), key)
                row[key] = row[key][:2]
    return pin(source)


def oracle(out, e, trace, profiles):
    """Enumerate the two missed fixtures without using the native evaluator."""
    path = profiles[e["candidate"]]
    inputs = [path, out / e["snapshot"] / "source.pb", *sorted(out.glob("donor-*.pb"))]
    require(e["inputs"] == len(inputs), out, "root inputs")
    exact = Exact(inputs)
    if not e.get("incremental"):
        # The oracle checks traversal counts only on cold evaluations.
        exact.screen(trace["screen"], e["incumbent"])
    best = exact.selected("single", set(), e["incumbent"])
    require(
        [p[0] for p in exact.envelope][: len(e["curve"])] == e["curve"],
        out,
        "oracle price",
    )
    require(bool(best) == e["eligible"], out, "oracle admission")
    if best:
        require(
            best[0] == e["total"]
            and list(best[2]) == e["selected"]
            and best[3] == trace["selected"]["root"],
            out,
            "oracle winner",
        )
        winner_tree(exact, out / Path(e["trace"]).with_suffix(".pb"), trace["selected"])
    return exact.trees


WORK = (
    "grammar_work",
    "identity_work",
    "screen_work",
    "chart_work",
    "quote_work",
    "repair_work",
    "publication_work",
)
CACHE = ("cache_work", "reused_nodes", "reused_rows", "reused_roots", "invalidated")


def inspect(dest, plan, key, mode):
    group, case = key.split("/")
    out, cmd, check = command(dest, plan, key, mode)
    solve, replay, r, p = (
        read(out / name)
        for name in ("solve.json", "check.json", "RESULT.json", "replay.json")
    )
    require(
        solve["argv"] == cmd
        and solve["returncode"] in (0, 3)
        and replay["argv"][1:] == check[1:]
        and not replay["returncode"],
        out,
        "command",
    )
    require(
        not r["pending"]
        and (
            r["globally_optimal"] or r["searches"] == 6 and r["stop"] == "round_limit"
        ),
        out,
        "incomplete trajectory",
    )
    for field in (
        "observations_sha256",
        "reference_sha256",
        "grammar",
        "lower_bound",
        "upper_bound",
        "gap",
        "status",
        "globally_optimal",
    ):
        require(r[field] == p[field], out, field)
    for field in ("TOTAL", "actual_UA", "literal_sha256"):
        require(r["best_checked"][field] == p["best_checked"][field], out, field)
    ev = list(map(json.loads, (out / "LEDGER.jsonl").read_text().splitlines()))
    require(len(p["evidence"]) == p["proofs"] == len(r["proofs"]), out, "proofs")
    for a, b in zip(
        (e for e in ev if e["event"] == "proof" and e["verified"]),
        p["evidence"],
        strict=True,
    ):
        require(
            all(
                a[k] == b[k] for k in ("dir", "snapshot", "lower_bound", "upper_bound")
            ),
            out,
            "proof",
        )
    s = r["settings"]
    single = mode != "pairs"
    reuse = mode == "reuse"
    require(
        s["access_request_only"]
        and s["access_screen"]
        and s["post_request"] == "single"
        and s["route"] == "exchange"
        and s.get("access_singleton", False) == single
        and s.get("access_incremental", False) == reuse,
        out,
        "settings",
    )
    profiles = {
        e["index"]: out / Path(e["file"]).relative_to(Path(ev[0]["file"]).parent)
        for e in ev
        if e["event"] == "profile"
    }
    commits = {e["snapshot"]: e for e in ev if e["event"] == "commit"}
    calls = []
    balance = ROUTE
    prior = False
    for e in ev:
        k = e["event"]
        if k not in CHARGES:
            continue
        if k == "route":
            require(balance == e["budget"], out, e)
        if k == "access":
            require(e["allowance"] == min(balance, s["access_work"]), out, "access cap")
        require(0 <= e["work"] <= balance, out, k)
        balance -= e["work"]
        if k != "access":
            continue
        require(
            e["prior"] == prior
            and e["id"] == len(calls)
            and e["remaining"] == balance
            and e["mode"] == "single"
            and e["stage"] == "request"
            and e["screened"]
            and e.get("singleton", False) == single
            and e.get("incremental", False) == reuse,
            out,
            e,
        )
        require(
            e.get("cache_work", 0) <= e["chart_work"] + e["screen_work"]
            and sum(e[w] for w in WORK) <= e["work"] <= e["allowance"],
            out,
            "overcharge",
            e,
        )
        prior = e["complete"]
        snap = commits[e["snapshot"]]
        row = {
            "case": case,
            "group": group,
            "mode": mode,
            "source": snap["source_sha256"],
            "literal": snap["witness_sha256"],
            "edges": snap["edges"],
            "eligible": int(e["eligible"]),
            "complete": int(prior),
            "gain": e["incumbent"] - e["total"] if e["eligible"] else 0,
            "trace": None,
            "winner": None,
            "oracle_trees": 0,
        }
        row.update(
            {
                w: e.get(w, 0)
                for w in (
                    *WORK,
                    *CACHE,
                    "cache_bytes",
                    "round",
                    "generation",
                    "id",
                    "work",
                    "products",
                    "rows",
                    "marks",
                    "roots",
                    "peak_bytes",
                    "stop",
                    "allowance",
                    "total",
                    "actual_ua",
                    "incumbent",
                )
            }
        )
        if prior:
            t = read(out / e["trace"])
            if reuse:
                require(
                    all(t["incremental"][k] == e[k] for k in (*CACHE, "cache_bytes")),
                    out,
                    "cache trace",
                )
                if not e["prior"]:
                    require(
                        not any(
                            e[k]
                            for k in ("reused_nodes", "reused_roots", "reused_rows")
                        ),
                        out,
                        "stale reuse",
                    )
            require(
                e["curve"] == t["envelope"]["curve"]
                and e["verified"] == bool(t["selected"]) == e["eligible"],
                out,
                e,
            )
            if group == "ample" and case in MISSES:
                row["oracle_trees"] = oracle(out, e, t, profiles)
                if e["id"] == 0:
                    require(
                        (e["incumbent"], e["total"]) == MISSES[case], out, "lost repair"
                    )
            row["winner"] = (
                digest(out / Path(e["trace"]).with_suffix(".pb"))
                if e["verified"]
                else None
            )
            row["quote"] = pin((e["curve"][:2], t["selected"]))
            row["slots"] = len(t["envelope"]["single"])
            row["priced_singles"] = sum(
                v is not None
                for r0 in [*t["roots"], t["envelope"]]
                for v in r0["single"]
            )
            row["survivors"] = t["screen"]["survivors"]
            row["trace"] = projection(t, single)
        else:
            require(
                not e["eligible"]
                and not e["verified"]
                and e["total"] is None
                and "trace" not in e
                and "curve" not in e,
                out,
                "partial",
            )
        calls.append(row)
    require(
        balance == r["route_remaining"] and ROUTE - balance == r["route_work"],
        out,
        "route",
    )
    for k, v in CHARGES.items():
        require(
            sum(e["work"] for e in ev if e["event"] == k) == r.get(v + "_work", 0),
            out,
            k,
        )
    require(
        len(calls) == r["access_calls"]
        and sum(x["eligible"] for x in calls) == r["post_repairs"],
        out,
        "calls",
    )
    if group == "ample":
        require(
            len(calls) >= 1 and all(x["complete"] for x in calls),
            out,
            "need larger cap",
        )
    run = {
        "case": case,
        "group": group,
        "mode": mode,
        "calls": len(calls),
        "graphs": len({x["source"] for x in calls}),
        "proofs": len(r["proofs"]),
        "searches": r["searches"],
        "route": r["route_work"],
        "cpu_s": solve["cpu_s"],
        "replay_s": replay["cpu_s"],
        "rss": solve["rss_kib"],
        "best": r["best_checked"]["TOTAL"],
        "ua": r["best_checked"]["actual_UA"],
        "floor": r["lower_bound"],
        "upper": r["upper_bound"],
        "gap": r["gap"],
        "source": r["grammar"]["source_sha256"],
        "literal": r["best_checked"]["literal_sha256"],
    }
    for w in ("work", "eligible", "complete", "gain", "oracle_trees", *WORK, *CACHE):
        run[w] = sum(x[w] for x in calls)
    for w in ("cache_bytes", "peak_bytes"):
        run[w] = max((x[w] for x in calls), default=0)
    return run, calls


def grade(dest, p):
    runs, calls, pairs = [], [], []
    for key in p["arms"]:
        trajectories = {m: inspect(dest, p, key, m) for m in MODES}
        for row, stages in trajectories.values():
            runs.append(row)
            calls.extend(stages)
        for ref, arm in combinations(MODES, 2):
            a, x = trajectories[arm]
            b, y = trajectories[ref]
            matching = full = 0
            for i, j in zip(x, y, strict=False):
                if (
                    not i["complete"]
                    or not j["complete"]
                    or any(
                        i[k] != j[k]
                        for k in ("source", "literal", "round", "incumbent")
                    )
                ):
                    continue
                matching += 1
                require(
                    i["quote"] == j["quote"] and i["winner"] == j["winner"],
                    key,
                    arm,
                    ref,
                    i["id"],
                    "disagree",
                )
                full += i["trace"] == j["trace"]
            ends = all(
                a[k] == b[k]
                for k in ("best", "floor", "upper", "gap", "literal", "source", "ua")
            )
            if a["group"] == "ample":
                require(
                    ends and matching == full == len(x) == len(y),
                    key,
                    ref,
                    arm,
                    "trajectory mismatch",
                    matching,
                    full,
                    len(x),
                    len(y),
                )
            pairs.append(
                {
                    "case": a["case"],
                    "group": a["group"],
                    "arm": arm,
                    "ref": ref,
                    "matched": matching,
                    "traces": full,
                    "same_endpoint": int(ends),
                    **{
                        k + "_saved": b[k] - a[k]
                        for k in (
                            "work",
                            "chart_work",
                            "route",
                            "best",
                            "gap",
                            "cpu_s",
                            "peak_bytes",
                        )
                    },
                }
            )
    totals = []
    for group in dict.fromkeys(r["group"] for r in runs):
        for mode in MODES:
            data = [r for r in runs if r["mode"] == mode and r["group"] == group]
            total = {"group": group, "mode": mode, "runs": len(data)}
            for k in (
                "calls",
                "graphs",
                "proofs",
                "searches",
                "route",
                "cpu_s",
                "replay_s",
                "best",
                "gap",
                "work",
                "eligible",
                "complete",
                "gain",
                *WORK,
                *CACHE,
            ):
                total[k] = sum(r[k] for r in data)
            for k in ("peak_bytes", "cache_bytes", "rss"):
                total[k] = max(r[k] for r in data)
            totals.append(total)
    for name, rows in (
        ("totals", totals),
        ("runs", runs),
        ("calls", calls),
        ("paired", pairs),
    ):
        write(dest / (name + ".tsv"), rows)
    report = {
        "driver": digest(Path(__file__)),
        "plan": digest(dest / "PLAN.json"),
        "runs": len(runs),
        "calls": len(calls),
        "proofs": sum(r["proofs"] for r in runs),
        "searches": sum(r["searches"] for r in runs),
        "oracle_trees_per_mode": sum(
            r["oracle_trees"] for r in runs if r["mode"] == "pairs"
        ),
    }
    (dest / "audit.json").write_text(json.dumps(report, indent=2) + "\n")
    print(json.dumps(report))


if __name__ == "__main__":
    main()
