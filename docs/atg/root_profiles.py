"""Reprice 29 historical requests with fresh, persistent and adaptive banks.

python3 -B docs/atg/root_profiles.py --build build --out /tmp/trajectory --cpus 10,12
"""

import argparse
import csv
import hashlib
import io
import json
import os
import shlex
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

import d2_profiles as base
from d2_profiles import ROOT, history, require, sha, write_table

ARMS = ("fresh", "persistent", "adaptive", "check")
PREVIOUS = "atg-d2.oLQh8lMS/profiles"
PREVIOUS_SHA = "86ecfc5007fac2ccee216851ebe98cb809736c25ccf30344782e997a1f281dae"


def build_driver(build, out):
    database = json.loads((build / "compile_commands.json").read_text())
    row = next(c for c in database if c["file"].endswith("/larch3_joint.cpp"))
    flags = shlex.split(row["command"].split(" -o ")[0])
    cpp = Path(__file__).resolve().with_suffix(".cpp")
    exe = out / "profile_replay"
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
    pins = {k: sha(build / k) for k in libraries}
    subprocess.run(cmd, check=True, cwd=build)
    require(pins == {k: sha(build / k) for k in libraries}, "concurrent rebuild")
    metadata = {
        "command": cmd,
        "argv": sys.argv,
        "driver_sha": sha(exe),
        "cpp_sha": sha(cpp),
        "script_sha": sha(Path(__file__)),
        "history_sha": sha(Path(base.__file__)),
        "libraries": pins,
    }
    (out / "build.json").write_text(json.dumps(metadata, indent=2) + "\n")
    return exe


def trial_ids(bundle):
    return [
        {k: v for k, v in trial.items() if k != "work"} for trial in bundle["prices"]
    ]


def direct_pins(archive):
    prior = archive / PREVIOUS / "runs.tsv"
    require(sha(prior) == PREVIOUS_SHA, "prior archive changed")
    with prior.open() as f:
        return {
            (r["case"], int(r["generation"])): (r["output_sha"], r["semantics_sha"])
            for r in csv.DictReader(f, delimiter="\t")
            if r["arm"] == "direct" and r["repeat"] == "0"
        }


def inspect(args, entry, path, row):
    t = json.loads(path.with_suffix(".json").read_text())
    b = t["bundles"]
    i = entry["generation"]
    require(
        t["status"] == row["status"] == "checked"
        and t["generation"] == i
        and (t["input_total"], t["input_ua"])
        == (entry["input_total"], entry["input_ua"])
        and len(b["prices"]) == row["trials"] == 16
        and not b["work_capped"],
        f"invalid request {path}",
    )
    win = b["prices"][b["winner"]]
    require(
        (win["total"], win["ua"]) == (row["TOTAL"], row["ua"]), "winning price mismatch"
    )
    pb = path.with_suffix(".pb")
    row["output_sha"] = sha(pb)
    old = args.archive / PREVIOUS / entry["case"] / "0-direct" / f"{i}.json"
    controls = json.loads(old.read_text())["bundles"]
    output_pin, semantic_pin = args.prior[(entry["case"], i)]
    require(
        output_pin == row["output_sha"]
        and trial_ids(controls) == trial_ids(b)
        and controls["winner"] == b["winner"],
        f"changed historical prices or winner {path}",
    )
    if row["arm"] in ("adaptive", "check"):
        row["policy"] = b.pop("reuse_policy")
        row["age"] = b.pop("reuse_age")
    else:
        # Older nonadaptive JSON readers must see the unchanged trace schema.
        row["policy"] = "persistent" if row["arm"] == "persistent" else "local"
        row["age"] = 0
    b["prices"] = trial_ids(b)
    for k in list(b):
        if k in ("pricing", "work") or k.startswith(
            ("bank_", "persistent_", "direct_")
        ):
            del b[k]
    row["semantic_sha"] = hashlib.sha256(
        json.dumps(t, sort_keys=True).encode()
    ).hexdigest()
    require(
        row["semantic_sha"] == semantic_pin, f"changed direct semantic trace {path}"
    )
    if row["arm"] != "adaptive":
        pb.unlink()


def replay(args, cpu, case, arm):
    entries = args.history[case]
    directory = args.out / case / arm
    directory.mkdir(parents=True)
    cmd = ["taskset", "-c", str(cpu), str(args.exe), arm]
    for e in entries:
        i = e["generation"]
        cmd.extend(
            [
                str(args.archive / e["source"]),
                str(args.archive / e["witness"]),
                str(i),
                str(e["input_total"] - 1),
                str(directory / str(i)),
            ]
        )
    p = subprocess.run(cmd, check=False, text=True, capture_output=True)
    (directory / "driver.tsv").write_text(p.stdout)
    require(p.returncode == 0, f"{case}/{arm} {p.stderr}")
    rows = []
    for e, fields in zip(
        entries, csv.DictReader(io.StringIO(p.stdout), delimiter="\t"), strict=True
    ):
        i = e["generation"]
        row = {
            "case": case,
            "arm": arm,
            "cpu": cpu,
            "generation": i,
            "change": e["change"],
        }
        row.update({k: int(v) if k != "status" else v for k, v in fields.items()})
        inspect(args, e, directory / str(i), row)
        rows.append(row)
    write_table(directory / "verified.tsv", rows)
    print(
        case,
        arm,
        sum(r["bank_work"] for r in rows),
        [r["policy"] for r in rows],
        flush=True,
    )
    return rows


def summarize(args, rows):
    totals = []
    changes = []
    for case, entries in args.history.items():
        by_key = {(r["arm"], r["generation"]): r for r in rows if r["case"] == case}
        age = 0
        for e in entries:
            i = e["generation"]
            f, p, a, c = [by_key[arm, i] for arm in ARMS]
            age = age + 1 if e["change"] == "grammar" else 1
            policy = "local" if age == 1 else "promote" if age == 2 else "reuse"
            require(
                all((r["policy"], r["age"]) == (policy, age) for r in (a, c))
                and (age > 1 or a["bank_live"] == 0)
                and (age > 2 or a["persistent_hits"] == 0),
                "unexpected adaptive policy",
            )
            require(
                len({r["semantic_sha"] for r in (f, p, a, c)}) == 1,
                "changed semantic trace",
            )
            require(
                a["bank_work"] == c["bank_work"]
                and a["work"] == c["work"] - c["direct_work"],
                "check mode changed cache",
            )
            require(
                len({r["work"] - r["bank_work"] for r in (f, p, a)}) == 1,
                "unrelated work changed",
            )
            changes.append(
                {
                    "case": case,
                    "generation": i,
                    "change": e["change"],
                    "policy": a["policy"],
                    "age": a["age"],
                    "fresh": f["bank_work"],
                    "persistent": p["bank_work"],
                    "adaptive": a["bank_work"],
                    "adaptive_minus_fresh": a["bank_work"] - f["bank_work"],
                    "adaptive_minus_persistent": a["bank_work"] - p["bank_work"],
                    "hits": a["persistent_hits"],
                    "binding": a["persistent_work"],
                    "live": a["bank_live"],
                }
            )
        for arm in ARMS:
            samples = [by_key[arm, e["generation"]] for e in entries]
            for group in ("all", "first", "tree", "grammar"):
                s = [r for r in samples if group == "all" or r["change"] == group]
                if not s:
                    continue
                sums = {
                    k: sum(r[k] for r in s)
                    for k in (
                        "work",
                        "bank_work",
                        "direct_work",
                        "persistent_work",
                        "persistent_hits",
                        "wall_ns",
                        "cpu_ns",
                        "trials",
                    )
                }
                totals.append(
                    dict(
                        case=case,
                        arm=arm,
                        change=group,
                        requests=len(s),
                        peak=max(r["bank_peak"] for r in s),
                        **sums,
                    )
                )
    write_table(args.out / "changes.tsv", changes)
    write_table(args.out / "summary.tsv", totals)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--build", type=Path, required=True)
    parser.add_argument(
        "--archive", type=Path, default=ROOT.parent / "ogi-phylo-results"
    )
    parser.add_argument("--out", type=Path, required=True)
    parser.add_argument("--cpus", default=str(min(os.sched_getaffinity(0))))
    parser.add_argument("--cases", default="d1,d4,Startmat")
    args = parser.parse_args()
    args.out = args.out.resolve()
    args.out.mkdir(parents=True, exist_ok=True)
    require(not any(args.out.iterdir()), "choose an empty directory")
    cpus = [int(c) for c in args.cpus.split(",")]
    require(len(cpus) <= 2 and set(cpus) <= os.sched_getaffinity(0), "invalid CPUs")
    args.history = {k: history(args.archive, k) for k in args.cases.split(",")}
    write_table(
        args.out / "inputs.tsv",
        [e for entries in args.history.values() for e in entries],
    )
    args.prior = direct_pins(args.archive)
    args.exe = build_driver(args.build.resolve(), args.out)

    def worker(cpu, jobs):
        return [r for case, arm in jobs for r in replay(args, cpu, case, arm)]

    lanes = [[] for _ in cpus]
    for case in args.history:
        for arm in ARMS:
            # Run the less expensive d1 and d4 sessions on one CPU.
            lane = 0 if case == "Startmat" and arm in ("fresh", "check") else -1
            lanes[lane].append((case, arm))
    with ThreadPoolExecutor(max_workers=len(cpus)) as pool:
        futures = [pool.submit(worker, cpu, jobs) for cpu, jobs in zip(cpus, lanes)]
        rows = [r for future in futures for r in future.result()]
    write_table(args.out / "runs.tsv", rows)
    summarize(args, rows)


if __name__ == "__main__":
    main()
