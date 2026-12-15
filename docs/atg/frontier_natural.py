"""Measure the shared proof reserve on uninterrupted natural grammar trajectories.

Use 'run FOLDER --install PREFIX' to capture and 'grade FOLDER' to audit.
The main comparison fixes both lifetime caps and starts from archived raw trees.
"""

import argparse
import concurrent.futures
import csv
import hashlib
import io
import itertools
import json
import os
import shutil
import statistics
import subprocess
import sys
import tempfile
import time
from collections import Counter, defaultdict
from pathlib import Path

RESULTS = Path(__file__).resolve().parents[3] / "ogi-phylo-results"
SMALL = ("d10", "d2", "d6", "d5", "d7", "d9", "d8")
CASES = ("d4", *SMALL)
ARMS = ("straight", "reserve")
PROOF = 20_000_000
TOTAL = 65_000_000
VERIFY = 120_000_000
VERIFY_HI = 1_000_000_000
SEED = 799403361
ROUNDS = 16


def require(value, context):
    if not value:
        raise ValueError(context)


def read(path):
    return json.loads(path.read_bytes())


def pin(path):
    with path.open("rb") as f:
        return hashlib.file_digest(f, "sha256").hexdigest()


def store(path, item):
    if path.exists():
        require(item == read(path), f"changed {path}")
        return
    with path.open("x") as f:
        json.dump(item, f, sort_keys=True, indent=2)
        f.write("\n")


def source(case):
    name = (
        "universal-spr-grammar.Y6PJCZcr"
        if case in ("d1", "d2", "d3", "d4")
        else "d1-d10-adaptive-comparison.3GiH1X2E"
    )
    return RESULTS / name / "runs" / case / "initial-cold/witness.pb"


def plan(out, install, cpus, high=False):
    binary = install / "bin/larch3"
    replay = install / "share/larch3/larch3_joint_replay.py"
    selected = ("d7", "d8") if high else CASES
    files = [binary, replay, *map(source, selected)]
    tasks = {}
    for i, case in enumerate(selected):
        for j, arm in enumerate(ARMS):
            lane = (i + j) % 2 + (2 if case != "d4" else 0)
            folder = out / "runs" / case / arm / "run"
            cmd = [
                binary,
                "joint",
                "--shared-grammar",
                "--source",
                source(case),
                "--out",
                folder,
                "--rounds",
                ROUNDS,
                "--slice-jobs",
                1,
                "--search-seconds",
                16,
                "--seconds",
                420,
                "--seed",
                SEED,
                "--proof-candidates",
                0,
                "--proof-work",
                PROOF,
                "--proof-total-work",
                TOTAL,
                "--verify-work",
                VERIFY_HI,
                "--verify-total-work",
                VERIFY_HI if high else VERIFY,
            ]
            if arm == "reserve":
                cmd.append("--proof-reserve")
            check = [
                sys.executable,
                "-B",
                replay,
                folder,
                "--larch3",
                binary,
                "--millis",
                180000,
                "--work",
                8_000_000_000,
            ]
            tasks[f"{case}/{arm}"] = {
                "cpu": cpus[lane],
                "solve": list(map(str, cmd)),
                "replay": list(map(str, check)),
            }
    return {
        "pins": {str(p): pin(p) for p in files},
        "tasks": tasks,
        "cpus": cpus,
        "install": str(install),
    }


def invoke(dest, phase, task):
    cmd = ["taskset", "-c", str(task["cpu"]), "timeout", "-k", "5", "480", *task[phase]]
    with (
        (dest / (phase + ".stdout")).open("xb") as stdout,
        (dest / (phase + ".stderr")).open("xb") as stderr,
    ):
        start = time.monotonic_ns()
        with subprocess.Popen(cmd, cwd=dest, stdout=stdout, stderr=stderr) as child:
            _, status, rusage = os.wait4(child.pid, 0)
            child.returncode = os.waitstatus_to_exitcode(status)
            elapsed = time.monotonic_ns() - start
    return {
        "argv": cmd,
        "returncode": child.returncode,
        "wall_ns": elapsed,
        "cpu_s": rusage.ru_utime + rusage.ru_stime,
        "rss_kib": rusage.ru_maxrss,
    }


def capture(out, key, task):
    folder = out / "runs" / key
    folder.mkdir(exist_ok=True, parents=True)
    for phase in ("solve", "replay"):
        file = folder / (phase + ".json")
        if not file.exists():
            store(file, invoke(folder, phase, task))
        status = read(file)["returncode"]
        if status not in ((0, 3) if phase == "solve" else (0,)):
            print(key, phase, "failed", status, flush=True)
            return
    result = read(folder / "run/RESULT.json")
    print(
        key,
        result["status"],
        result["stop"],
        result["searches"],
        result["lower_bound"],
        result["upper_bound"],
        result["best_checked"]["TOTAL"],
        result["attempts"],
        result.get("proof_deferrals", 0),
        flush=True,
    )


def run(out, install, cpus, high):
    require(
        len(set(cpus)) == len(cpus) == 4 and set(cpus) <= os.sched_getaffinity(0),
        "four CPU lanes",
    )
    config = plan(out, install, cpus, high)
    out.mkdir(exist_ok=True, parents=True)
    store(out / "PLAN.json", config)

    def lane(cpu):
        for key, task in config["tasks"].items():
            if task["cpu"] == cpu:
                capture(out, key, task)

    with concurrent.futures.ThreadPoolExecutor(4) as pool:
        list(pool.map(lane, cpus))


def lines(path):
    return [json.loads(v) for v in path.read_bytes().splitlines()]


def fields(line):
    return dict(word.split("=", 1) for word in line.split() if "=" in word)


def diagnose(folder, config, key, entry, measure):
    # Reprice failed verification only. The new result cannot update the controller's certified interval.
    root = folder / "runs" / key / "run" / entry["dir"]
    dest = folder / "diagnostics" / key / (entry["dir"] + ".json")
    binary = Path(config["install"]) / "bin/larch3"
    files = ("source.pb", "witness.pb", "proof.txt")
    pins = {name: pin(root / name) for name in files}
    script = 'load(S,"source.pb");\nload(W,"witness.pb");\ntopology_verify(S,W,"proof.txt",2000000000,4294967296,120000);\n'
    cmd = [
        "taskset",
        "-c",
        str(config["tasks"][key]["cpu"]),
        str(binary),
        "--script-mode",
        "submission",
        "--script",
        "check.l3",
    ]
    if measure and not dest.exists():
        dest.parent.mkdir(parents=True, exist_ok=True)
        with tempfile.TemporaryDirectory() as tmp:
            tmp = Path(tmp)
            for name in files:
                shutil.copyfile(root / name, tmp / name)
            (tmp / "check.l3").write_text(script)
            rp = subprocess.run(
                cmd, cwd=tmp, capture_output=True, check=False, text=True, timeout=140
            )
        store(
            dest,
            {
                "argv": cmd,
                "script": script,
                "pins": pins,
                "status": rp.returncode,
                "stdout": rp.stdout,
                "stderr": rp.stderr,
            },
        )
    rec = read(dest)
    require(
        rec["pins"] == pins and rec["argv"] == cmd and rec["script"] == script, dest
    )
    line = next(
        (x for x in rec["stdout"].splitlines() if x.startswith("topology_verify S ")),
        None,
    )
    require(line and rec["status"] == 0, rec)
    return fields(line)


def diagnostic_pass(folder):
    config = read(folder / "PLAN.json")
    require(
        all(pin(Path(file)) == sha for file, sha in config["pins"].items()),
        "changed inputs",
    )

    def lane(cpu):
        for key, t in config["tasks"].items():
            if t["cpu"] != cpu:
                continue
            for entry in lines(folder / "runs" / key / "run/LEDGER.jsonl"):
                if (
                    entry["event"] == "proof"
                    and entry["stop"] == "verification_unresolved"
                ):
                    r = diagnose(folder, config, key, entry, True)
                    print(
                        key,
                        entry["dir"],
                        entry["verify_work"],
                        r["work"],
                        r["status"],
                        flush=True,
                    )

    with concurrent.futures.ThreadPoolExecutor(4) as pool:
        list(pool.map(lane, config["cpus"]))


def table(path, rows):
    data = io.StringIO()
    columns = dict.fromkeys(k for row in rows for k in row)
    writer = csv.DictWriter(
        data, fieldnames=columns, delimiter="\t", lineterminator="\n"
    )
    writer.writeheader()
    writer.writerows(rows)
    if path.exists():
        require(path.read_text() == data.getvalue(), path)
    else:
        path.write_text(data.getvalue())


def check_budget(e, reserve, remaining, verify_left, forecast):
    hold = reserve and forecast and e["reason"] != "final"
    p, v = (PROOF, forecast) if hold else (0, 0)
    if remaining == 0 or verify_left == 0:
        p, v = 0, 0
        require(
            e["event"] == "proof_skip"
            and e["stop"]
            == ("proof_total_work" if not remaining else "verify_total_work"),
            e,
        )
    elif remaining // 2 < p or verify_left // 2 < v:
        require(
            e["event"] == "proof_defer"
            and e["stop"]
            == ("production_reserve" if remaining // 2 < p else "verification_reserve"),
            e,
        )
    else:
        require(e["event"] == "proof", e)
        require(e["work"] <= e["proof_allowance"] == min(PROOF, remaining - p), e)
        require(
            e["verify_work"]
            <= e["verify_allowance"]
            == min(VERIFY_HI, verify_left - v),
            e,
        )
        require(e["guide_work"] <= e["guide_allowance"] == remaining - p - e["work"], e)
    require(
        (e.get("production_reserve", 0), e.get("verification_reserve", 0)) == (p, v), e
    )


def check_run(folder, task):
    for phase in ("solve", "replay"):
        rec = read(folder / (phase + ".json"))
        require(rec["returncode"] in ((0, 3) if phase == "solve" else (0,)), rec)
        require(
            rec["argv"]
            == [
                "taskset",
                "-c",
                str(task["cpu"]),
                "timeout",
                "-k",
                "5",
                "480",
                *task[phase],
            ],
            rec,
        )
    rp = read(folder / "replay.stdout")
    native = read(folder / "run/RESULT.json")
    for key in (
        "observations_sha256",
        "reference_sha256",
        "status",
        "globally_optimal",
        "grammar",
        "lower_bound",
        "upper_bound",
        "gap",
    ):
        require(rp[key] == native[key], (folder, key))
    for key in ("TOTAL", "actual_UA", "literal_sha256"):
        require(rp["best_checked"][key] == native["best_checked"][key], (folder, key))
    require(
        native["proofs"] == [p["dir"] for p in rp["evidence"]]
        and rp["proofs"] == len(native["proofs"]),
        folder,
    )
    require(rp["source_file_sha256"] == pin(Path(task["solve"][4])), folder)
    require(native["stop"] == "round_limit" and native["searches"] == ROUNDS, folder)
    return native, rp


def receipt(out, key, config, e, root, verified):
    f = root / e["dir"]
    with (f / "proof.txt").open() as stream:
        h = fields(stream.readline())
    advisory = lines(f / "grammar.jsonl")
    g = advisory[0]
    with_evidence = e["verified"]
    require(with_evidence == (e["dir"] in verified), e)
    diag = None
    if with_evidence:
        record = verified[e["dir"]]
        require(
            record["snapshot"] == e["snapshot"]
            and record["proof_sha256"] == pin(f / "proof.txt"),
            e,
        )
        require(
            all(record[k] == e[k] == int(h[k]) for k in ("lower_bound", "upper_bound")),
            e,
        )
    elif e["stop"] == "verification_unresolved":
        d = diagnose(out, config, key, e, False)
        require(
            d["status"] == "verified"
            and all(h[k] == d[k] for k in ("lower_bound", "upper_bound")),
            e,
        )
        diag = int(d["work"])
    else:
        require(e["stop"] == "production_incomplete" and not e["verify_work"], e)
    return dict(
        phase=h["phase"],
        lower_phase=h["lower_phase"],
        receipt_status=h["status"],
        receipt_U=int(h["upper_bound"]) if h["upper_available"] == "1" else None,
        K=int(h["target"]) if h["target_available"] == "1" else None,
        cutoff_targets=",".join(
            str(r["target"])
            for r in advisory
            if r["event"] == "scope" and r["channel"] == "receipt"
        ),
        diagnostic_verify_work=diag,
        **{
            k: g[k]
            for k in (
                "leaves",
                "sites",
                "nominated",
                "nomination_work",
                "probe_work",
                "cutoff_work",
            )
        },
    )


def audit(out, config, key, high, tables):
    folder = out / "runs" / key
    result, rp = check_run(folder, config["tasks"][key])
    root = folder / "run"
    ledger = lines(root / "LEDGER.jsonl")
    case, arm = key.split("/")
    tag = {"case": case, "arm": arm}
    checked = result["best_checked"]
    verified = {e["dir"]: e for e in rp["evidence"]}
    profiles = {}
    commits = []
    searches = []
    attempts = {}
    guides = {}
    prod = replay = forecast = 0
    limit = VERIFY_HI if high else VERIFY
    lo = hi = None
    counts = Counter(e["event"] for e in ledger)
    for e in ledger:
        kind = e["event"]
        if kind == "profile":
            profiles[e["index"]] = e
        elif kind == "commit":
            for name in ("source", "witness"):
                require(
                    pin(root / e["snapshot"] / (name + ".pb")) == e[name + "_sha256"], e
                )
            commits.append(e)
            tables["commits"].append({**tag, **e})
        elif kind.startswith("proof"):
            check_budget(e, arm == "reserve", TOTAL - prod, limit - replay, forecast)
            before = forecast
            snap = commits[-1]
            context = dict(
                **tag,
                after_search=len(searches),
                U=profiles[e["candidate"]]["total"],
                forecast=before,
                nodes=snap["nodes"],
                edges=snap["edges"],
                source_hash=snap["source_sha256"],
                witness_hash=snap["witness_sha256"],
            )
            if kind == "proof":
                require(
                    e["snapshot"] == snap["snapshot"] and e["dir"] not in attempts, e
                )
                detail = receipt(out, key, config, e, root, verified)
                prod += e["work"] + e["guide_work"]
                replay += e["verify_work"]
                forecast = max(
                    before, min(VERIFY_HI, max(1, (5 * e["verify_work"] + 3) // 4))
                )
                if e["verified"]:
                    lo = max(lo or 0, e["lower_bound"])
                    hi = min(hi or e["upper_bound"], e["upper_bound"])
                if e["guided"]:
                    require(e["verified"], e)
                    guides[e["dir"]] = (
                        context["source_hash"]
                        + "/"
                        + context["witness_hash"]
                        + "/"
                        + e["guide_method"]
                    )
                row = {**context, **e, **detail}
                attempts[e["dir"]] = row
                tables["attempts"].append(row)
            else:
                tables["skips"].append({**context, **e})
            require(
                (prod, replay) == (e["fresh_proof_work"], e["fresh_verify_work"]), e
            )
        elif kind == "search":
            snap = commits[-1]
            require(
                e["dir"] == snap["snapshot"]
                and e["total"] == snap["total"]
                and e["generation"] == snap["generation"],
                e,
            )
            require(e["seed"] == SEED + len(searches) and e["exact"], e)
            guide = e.get("guide_proof")
            require(e["guided"] == (guide in guides), e)
            row = {
                **tag,
                "round": len(searches) + 1,
                **e,
                "nodes": snap["nodes"],
                "edges": snap["edges"],
                "source_hash": snap["source_sha256"],
                "witness_hash": snap["witness_sha256"],
                "L": lo,
                "U": hi,
                "guide_origin": guides.get(guide),
                "guide_positive_sites": attempts.get(guide, {}).get("positive_sites"),
            }
            searches.append(row)
            tables["searches"].append(row)
    require(result["proofs"] == [k for k, r in attempts.items() if r["verified"]], key)
    require(
        (prod, replay, lo, hi)
        == (
            result["fresh_proof_work"],
            result["fresh_verify_work"],
            result["lower_bound"],
            result["upper_bound"],
        ),
        key,
    )
    require(
        (len(attempts), counts["proof_skip"], counts["proof_defer"])
        == (
            result["attempts"],
            result["proof_skips"],
            result.get("proof_deferrals", 0),
        ),
        key,
    )
    require(len(commits) == rp["grammar_commits"] and len(searches) == ROUNDS, key)
    require(
        checked["literal_sha256"] == profiles[checked["candidate"]]["literal_sha256"],
        key,
    )
    row = dict(
        **tag,
        initial=commits[0]["total"],
        L=lo,
        U=hi,
        gap=result["gap"],
        checked=checked["TOTAL"],
        ua=checked["actual_UA"],
        lag=hi - checked["TOTAL"] if hi is not None else None,
        checked_minus_L=checked["TOTAL"] - lo if lo is not None else None,
        attempts=len(attempts),
        verified=len(verified),
        skips=counts["proof_skip"],
        deferred=counts["proof_defer"],
        proof_work=prod,
        guide_work=sum(t["guide_work"] for t in attempts.values()),
        verify_work=replay,
        guides=len(guides),
        guided_searches=sum(t["guided"] for t in searches),
        requests=result["requests"],
        initial_nodes=commits[0]["nodes"],
        initial_edges=commits[0]["edges"],
        nodes=commits[-1]["nodes"],
        edges=commits[-1]["edges"],
        generation=commits[-1]["generation"],
        graph_changes=sum(
            a["source_sha256"] != b["source_sha256"]
            for a, b in itertools.pairwise(commits)
        ),
        distinct_sources=len({c["source_sha256"] for c in commits}),
        initial_hash=commits[0]["source_sha256"],
        final_hash=commits[-1]["source_sha256"],
        literal=checked["literal_sha256"],
    )
    tables["summary"].append(row)
    return row, searches


def pair(straight, reserve):
    a, aa = straight
    b, bb = reserve
    require(a["initial_hash"] == b["initial_hash"], a)

    def delta(k):
        return b[k] - a[k] if None not in (b[k], a[k]) else None

    joined = list(zip(aa, bb, strict=True))

    def first(k):
        return next((x["round"] for x, y in joined if x[k] != y[k]), None)

    return {
        "case": a["case"],
        "gap_delta": delta("gap"),
        "floor_delta": delta("L"),
        "upper_delta": delta("U"),
        "checked_delta": delta("checked"),
        "proof_delta": delta("proof_work"),
        "verify_delta": delta("verify_work"),
        "guided_lost": sum(x["guided"] and not y["guided"] for x, y in joined),
        "guided_gained": sum(y["guided"] and not x["guided"] for x, y in joined),
        "changed_origin": sum(
            x["guided"] and y["guided"] and x["guide_origin"] != y["guide_origin"]
            for x, y in joined
        ),
        "first_guide_diff": first("guide_origin"),
        "first_graph_diff": first("source_hash"),
        "first_total_diff": first("total"),
        "same_final_graph": a["final_hash"] == b["final_hash"],
        "same_best": a["literal"] == b["literal"],
    }


def grade(out, high):
    config = read(out / "PLAN.json")
    expected = plan(out, Path(config["install"]), config["cpus"], high)
    for key, t in expected["tasks"].items():
        t["replay"][0] = config["tasks"][key]["replay"][0]
    require(config == expected, "plan or binary changed")
    tables = defaultdict(list)
    for case in ("d7", "d8") if high else CASES:
        row = pair(
            *(audit(out, config, case + "/" + arm, high, tables) for arm in ARMS)
        )
        tables["paired"].append(row)
        print(row)
    groups = defaultdict(list)
    for t in tables["attempts"]:
        groups[(t["phase"], t["lower_phase"], t["stop"])].append(t["verify_work"])
    for (phase, lower_phase, stop), raw in sorted(groups.items()):
        xs = sorted(raw)
        tables["verification"].append(
            {
                "phase": phase,
                "lower_phase": lower_phase,
                "stop": stop,
                "n": len(xs),
                "minimum": xs[0],
                "median": statistics.median(xs),
                "p90": xs[(9 * len(xs) - 1) // 10],
                "maximum": xs[-1],
            }
        )
    for name, rows in tables.items():
        table(out / (name + ".tsv"), rows)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("command", choices=("run", "grade", "diagnose"))
    parser.add_argument("folder", type=Path)
    parser.add_argument("--install", type=Path)
    parser.add_argument(
        "--high-verify",
        action="store_true",
        help="d7 and d8 sensitivity at one billion lifetime verification units",
    )
    parser.add_argument("--cpus", default="0,1,2,3")
    args = parser.parse_args()
    if args.command == "run":
        require(args.install, "--install required")
        run(
            args.folder.resolve(),
            args.install.resolve(),
            [int(x) for x in args.cpus.split(",")],
            args.high_verify,
        )
    elif args.command == "diagnose":
        diagnostic_pass(args.folder.resolve())
    else:
        grade(args.folder.resolve(), args.high_verify)


if __name__ == "__main__":
    main()
