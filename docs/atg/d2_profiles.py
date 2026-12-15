"""Profile whole C++ requests over frozen changes of owner and literal.

From the checkout with an existing public Release build run

    python3 -B docs/atg/d2_profiles.py --build build --out /tmp/epochs --cpus 10,12 --startmat-rounds 1

Use --cases d1 --rounds 1 --trials 1 for a short one-layout control.
The driver also accepts an arbitrary sequence of calls in a single process.
"""

import argparse
import csv
import hashlib
import io
import json
import os
import shlex
import statistics
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
SUITE = "same-tree-drift-qualification.lvUGGl18/suite-v2"
INPUTS = {
    "d1": (
        f"{SUITE}/d1/larch/run",
        "166f04633de7e47d72e35c7f8362d46ddbc8909d4a011421ed60f9f635dc5e30",
    ),
    "d4": (
        f"{SUITE}/d4/larch/run",
        "66cacaa3df1d13beeddecc02d6d35291ce4bcde0a3c346239dee12d1d6ea44a6",
    ),
    "Startmat": (
        "startmat-deep-streaming.H0QRZ4ZW/stream/work",
        "66062edb959858a0bcd76a8aba7c7348f217cdb9688f193350e71556a1c0b167",
    ),
}
ARMS = ("direct", "cold", "persistent")


def require(ok, reason):
    if not ok:
        raise ValueError(reason)


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def write_table(path, rows):
    with path.open("x") as f:
        writer = csv.DictWriter(
            f, fieldnames=rows[0], delimiter="\t", lineterminator="\n"
        )
        writer.writeheader()
        writer.writerows(rows)


def history(archive, case):
    folder, digest = INPUTS[case]
    path = archive / folder / "LEDGER.jsonl"
    require(sha(path) == digest, f"ledger changed at {path}")
    rows = []
    for line in path.read_text().splitlines():
        event = json.loads(line)
        r = event.get("result")
        if (
            not isinstance(r, dict)
            or r.get("chart_state") != "exact"
            or not r.get("witness")
        ):
            continue
        if rows and r["generation"] == rows[-1]["generation"]:
            require(
                r["source"]["sha256"] == rows[-1]["source_sha"],
                "two sources for generation",
            )
            continue
        require(
            r["generation"] == len(rows) and r["score"]["TOTAL"] == r["exact_total"],
            "nonconsecutive or unattained",
        )
        row = {
            "case": case,
            "generation": r["generation"],
            "event": event["event"],
            "input_total": r["score"]["TOTAL"],
            "input_ua": r["score"]["actual_UA"],
        }
        for field in ("source", "witness"):
            pin = r[field]
            file = pin["path"].split("/ogi-phylo-results/")[1]
            require(sha(archive / file) == pin["sha256"], f"changed file {file}")
            row[field] = file
            row[f"{field}_sha"] = pin["sha256"]
        require(
            not rows or rows[-1]["source_sha"] != row["source_sha"], "repeated source"
        )
        row["change"] = (
            "first"
            if not rows
            else "tree"
            if row["witness_sha"] != rows[-1]["witness_sha"]
            else "grammar"
        )
        rows.append(row)
    require(len(rows) == (7 if case == "Startmat" else 11), "incomplete history")
    return rows


def build_driver(build, out):
    database = json.loads((build / "compile_commands.json").read_text())
    row = next(c for c in database if c["file"].endswith("/larch3_joint.cpp"))
    flags = shlex.split(row["command"].split(" -o ")[0])
    cpp = Path(__file__).resolve().with_suffix(".cpp")
    exe = out / "profile_replay"
    # Same compiler and static dependencies as the public request test.
    libraries = [
        "liblarch3_runtime.a",
        "liblarch3_core.a",
        "libogi/common/libogi_io.a",
        "libogi/common/libogi_memory.a",
        "ckit/libckit_grammar.a",
        "ckit/libckit_core.a",
    ]
    cmd = [
        *flags,
        str(cpp),
        "-Wl,--gc-sections",
        "-nodefaultlibs",
        "-Wl,-z,defs,-z,now,--no-undefined",
        *libraries,
        "-lgcc",
        "-lc",
        "-o",
        str(exe),
    ]
    subprocess.run(cmd, check=True, cwd=build)
    provenance = {
        "command": cmd,
        "driver_sha": sha(exe),
        "cpp_sha": sha(cpp),
        "libraries": {str(p): sha(build / p) for p in libraries},
    }
    (out / "build.json").write_text(json.dumps(provenance, indent=2) + "\n")
    return exe


def compare(trace, row, binary):
    q = json.loads(trace.read_text())
    require(
        q["input_total"] == row["input_total"] and q["input_ua"] == row["input_ua"],
        "unmatched literal",
    )
    require(
        q["generation"] == row["generation"] and q["status"] == "checked",
        "unverified proposal",
    )
    b = q["bundles"]
    prices = b["prices"]
    require(len(prices) == row["trials"] and prices, "incomplete menu")
    win = prices[b["winner"]]
    require(
        (win["total"], win["ua"]) == (row["TOTAL"], row["ua"]), "winning price mismatch"
    )
    # Everything except instrumentation and pricing policy must agree.
    for p in prices:
        del p["work"]
    for field in list(b):
        if field in ("pricing", "work") or field.startswith(
            ("bank_", "persistent_", "direct_")
        ):
            del b[field]
    return {
        "semantics_sha": hashlib.sha256(
            json.dumps(q, sort_keys=True).encode()
        ).hexdigest(),
        "output_sha": sha(binary),
    }


def run(args, cpu, session, arm, rep, jobs):
    policy = (
        "direct"
        if arm == "direct"
        else "check"
        if arm in ("check", "reset")
        else "bank"
    )
    capacity = {"direct": 0, "cold": 0, "tiny": 1024}.get(arm, args.bank_mib << 20)
    directory = args.out / session / f"{rep}-{arm}"
    directory.mkdir(parents=True)
    cmd = [
        "taskset",
        "-c",
        str(cpu),
        str(args.exe),
        policy,
        str(capacity),
        str(args.trials),
    ]
    prefixes = []
    for i, (job, limit) in enumerate(jobs):
        prefix = directory / str(i)
        prefixes.append(prefix)
        cmd.extend(
            [
                str(args.archive / job["source"]),
                str(args.archive / job["witness"]),
                str(job["generation"]),
                str(job["input_total"] - 1),
                str(limit),
                str(prefix),
            ]
        )
    result = subprocess.run(cmd, text=True, capture_output=True, check=False)
    (directory / "driver.tsv").write_text(result.stdout)
    require(result.returncode == 0, f"{directory}: {result.stderr}")
    rows = []
    for (job, limit), prefix, fields in zip(
        jobs,
        prefixes,
        csv.DictReader(io.StringIO(result.stdout), delimiter="\t"),
        strict=True,
    ):
        row = {
            "session": session,
            "arm": arm,
            "repeat": rep,
            "cpu": cpu,
            "capacity": capacity,
            "work_limit": limit,
        }
        row.update(
            {
                k: job[k]
                for k in ("case", "generation", "change", "input_total", "input_ua")
            }
        )
        row.update({k: int(v) if k != "status" else v for k, v in fields.items()})
        binary, trace = prefix.with_suffix(".pb"), prefix.with_suffix(".json")
        if limit == 1:
            require(
                not binary.exists()
                and not trace.exists()
                and row["status"] == "capped",
                "published after stop",
            )
            row.update(semantics_sha="", output_sha="")
        else:
            row.update(compare(trace, row, binary))
            if arm != "direct" or rep:
                binary.unlink()
        rows.append(row)
    return rows


def bench(args, case, cpu, validate):
    jobs = [(entry, 10_000_000_000) for entry in args.history[case]]
    if validate:
        return run(args, cpu, case, "check", 0, jobs)
    rows = []
    rounds = (
        args.startmat_rounds
        if case == "Startmat" and args.startmat_rounds
        else args.rounds
    )
    for rep in range(rounds):
        start = rep % len(ARMS)
        for arm in ARMS[start:] + ARMS[:start]:
            rows.extend(run(args, cpu, case, arm, rep, jobs))
            print(case, arm, rep, flush=True)
    return rows


def controls(args):
    if not {"d1", "d4"} <= set(args.history):
        return []
    d1, d4 = args.history["d1"], args.history["d4"]
    limit = 10_000_000_000
    cpu = args.cpus[0]
    tiny = run(args, cpu, "controls", "tiny", 0, [(d1[0], limit), (d1[1], limit)])
    require(
        all(r["bank_fallbacks"] and not r["persistent_hits"] for r in tiny),
        "tiny cache must fall back",
    )
    reset = run(
        args,
        cpu,
        "controls",
        "reset",
        0,
        [(d1[0], limit), (d1[1], 1), (d1[1], limit), (d4[0], limit), (d1[0], limit)],
    )
    require(
        all(r["persistent_resets"] and not r["persistent_hits"] for r in reset[-2:]),
        "basis mismatch was not reset",
    )
    return tiny + reset


def summarize(rows):
    by_key = {}
    for row in rows:
        if row["status"] == "capped":
            continue
        key = (row["case"], row["generation"])
        value = (row["semantics_sha"], row["output_sha"])
        require(
            by_key.setdefault(key, value) == value,
            f"changed prices, identity, or output at {key}",
        )
    stats = []
    measured = [r for r in rows if r["arm"] in ARMS]
    for case in sorted({r["case"] for r in measured}):
        for arm in ARMS:
            samples = [r for r in measured if r["arm"] == arm and r["case"] == case]
            for change in ("all", "first", "tree", "grammar"):
                subset = [
                    r for r in samples if change == "all" or r["change"] == change
                ]
                if not subset:
                    continue
                sums = {}
                keys = (
                    "wall_ns",
                    "cpu_ns",
                    "work",
                    "bank_work",
                    "direct_work",
                    "persistent_work",
                    "persistent_hits",
                    "bank_hits",
                    "bank_fallbacks",
                    "trials",
                )
                for k in keys:
                    totals = [
                        sum(r[k] for r in subset if r["repeat"] == rep)
                        for rep in sorted({r["repeat"] for r in subset})
                    ]
                    if k not in ("cpu_ns", "wall_ns"):
                        require(len(set(totals)) == 1, "nondeterministic meter")
                    sums[k] = statistics.median(totals)
                stats.append(
                    dict(
                        case=case,
                        arm=arm,
                        change=change,
                        requests=sum(r["repeat"] == 0 for r in subset),
                        peak=max(r["bank_peak"] for r in subset),
                        **sums,
                    )
                )
    return stats


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--build", type=Path, required=True)
    parser.add_argument(
        "--archive", type=Path, default=ROOT.parent / "ogi-phylo-results"
    )
    parser.add_argument("--out", type=Path, required=True)
    parser.add_argument("--cases", default="d1,d4,Startmat")
    parser.add_argument("--rounds", type=int, default=3)
    parser.add_argument("--startmat-rounds", type=int, default=0)
    parser.add_argument("--trials", type=int, default=16)
    parser.add_argument(
        "--startmat-generations", type=int, default=7, choices=range(1, 8)
    )
    parser.add_argument("--bank-mib", type=int, default=64)
    parser.add_argument("--cpus", default=str(min(os.sched_getaffinity(0))))
    args = parser.parse_args()
    args.cpus = [int(v) for v in args.cpus.split(",")]
    require(
        len(args.cpus) <= 2 and set(args.cpus) <= os.sched_getaffinity(0),
        "invalid CPUs",
    )
    require(
        args.rounds >= 1
        and args.startmat_rounds >= 0
        and 1 <= args.trials <= 4096
        and 1 <= args.bank_mib < 2048,
        "invalid controls",
    )
    args.out = args.out.resolve()
    args.out.mkdir(parents=True, exist_ok=True)
    require(not any(args.out.iterdir()), "choose a fresh output directory")
    args.history = {k: history(args.archive, k) for k in args.cases.split(",")}
    if "Startmat" in args.history:
        args.history["Startmat"] = args.history["Startmat"][: args.startmat_generations]
    (args.out / "invocation.json").write_text(
        json.dumps(
            {
                "argv": sys.argv,
                "script_sha": sha(Path(__file__)),
                "ledgers": {k: INPUTS[k] for k in args.history},
            },
            indent=2,
        )
        + "\n"
    )
    write_table(
        args.out / "inputs.tsv", [r for case in args.history.values() for r in case]
    )
    args.exe = build_driver(args.build.resolve(), args.out)
    with ThreadPoolExecutor(max_workers=len(args.cpus)) as executor:
        # All timed comparisons for one case run serially on one CPU.
        # Independent check-mode sessions may use the other worker.
        lanes = [[] for _ in args.cpus]
        for case in args.history:
            lanes[-1 if case == "Startmat" else 0].append((case, False))
        for case in args.history:
            lanes[0 if case == "Startmat" else -1].append((case, True))
        futures = [
            executor.submit(
                lambda i: [
                    r
                    for case, validate in lanes[i]
                    for r in bench(args, case, args.cpus[i], validate)
                ],
                i,
            )
            for i in range(len(lanes))
        ]
        rows = [r for future in futures for r in future.result()]
    rows.extend(controls(args))
    write_table(args.out / "runs.tsv", rows)
    write_table(args.out / "summary.tsv", summarize(rows))


if __name__ == "__main__":
    main()
