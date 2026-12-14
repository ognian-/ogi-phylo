"""Pair joint search with and without site guidance on the archived d-series.

Example from the repository root

  python3 -B docs/atg/qualify_joint.py --larch3 build/larch3 --out /tmp/paired \
      --cpus 8,9 --cases d4,d4-combined,d4-native,d5,d9 --diagnostic

Each lane gives both arms of a pair the same logical CPU, inputs and limits.
Arm order alternates and reverses across repetitions. Replay runs separately
after both arms. Positive score gains in paired.tsv favor guidance. Timing
deltas are guided minus unguided wall seconds, excluding external replay.
The two additional d4 cases exchange the same two 14,240 literals in opposite
orders. They are sensitivity checks, not independent datasets. The optional
d4-proof run is a single proof-only diagnostic excluded from paired.tsv.
A proved optimum before search gives no evidence about search ordering.
"""

import argparse
import csv
import hashlib
import json
import os
import shutil
import subprocess
import sys
import time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
ARCHIVE = ROOT.parent / "ogi-phylo-results" / "atg-d-series.LJznLdHb"
REPLAY = ROOT / "tools/larch3_joint_replay.py"
PANEL = [f"d{i}" for i in range(1, 11)] + ["d4-combined", "d4-native"]
EXACT = {"d5": 392, "d9": 1770}
PINS = ("observations_sha256", "reference_sha256")
COUNTERS = (
    "guided_paths",
    "guided_seeds",
    "guided_targets",
    "moved_targets",
    "path_nominated",
    "path_joins",
    "repair_quotes",
    "repair_open",
    "selected",
    "attempted_targets",
    "trials",
    "offers",
)


def read(path):
    return json.loads(path.read_text())


def write(path, data):
    path.write_text(json.dumps(data, indent=2, sort_keys=True) + "\n")


def ledger(folder):
    with (folder / "LEDGER.jsonl").open() as stream:
        return [json.loads(line) for line in stream]


def digest(path):
    h = hashlib.sha256()
    with path.open("rb") as stream:
        while chunk := stream.read(1 << 20):
            h.update(chunk)
    return h.hexdigest()


def require(ok, message):
    if not ok:
        raise ValueError(message)


def inputs(archive, case):
    dataset = case.split("-")[0]
    sections = ["checked-search", "checked-baseline"]
    if case != dataset:
        sections = ["combined", "native-merge"]
        if case != "d4-combined":
            sections.reverse()
    pair = {}
    for role, section in zip(("source", "donor"), sections):
        folder = archive / section / dataset
        tree = folder / "witness.pb"
        rec = read(folder / "result.json")
        h = rec["header"]
        require(
            rec["verified"]["status"] == "verified"
            and h["scope"] == "all_topologies"
            and h["scoring"] == "unit_free_internal_fixed_reference_ua",
            f"bad receipt in {folder}",
        )
        pair[role] = dict(
            path=str(tree),
            file_sha256=digest(tree),
            literal_sha256=h["witness_sha256"],
            total=h["upper_bound"],
            ua=h["actual_ua"],
            **{key: h[key] for key in PINS},
        )
    a, b = pair["source"], pair["donor"]
    require(all(a[k] == b[k] for k in PINS), f"input observations differ on {case}")
    if case != dataset:
        require(
            a["total"] == b["total"] == 14240 and a["file_sha256"] != b["file_sha256"],
            "the d4 equal-score control needs two distinct 14,240 literals",
        )
    return pair


def invoke(argv, folder, name, timeout):
    start = time.monotonic()
    with (
        (folder / f"{name}.stdout").open("xb") as out,
        (folder / f"{name}.stderr").open("xb") as err,
    ):
        proc = subprocess.run(
            argv,
            cwd=folder,
            stdin=subprocess.DEVNULL,
            stdout=out,
            stderr=err,
            timeout=timeout,
            check=False,
        )
    info = {
        "argv": argv,
        "returncode": proc.returncode,
        "elapsed_s": round(time.monotonic() - start, 6),
    }
    write(folder / f"{name}.json", info)
    return info


def telemetry(folder, entries, arm):
    searches, jobs = [], []
    usable = set()
    for row in entries:
        if row["event"] == "proof" and row["verified"] and row["guided"]:
            usable.add(row["dir"])
        if row["event"] != "search":
            continue
        if row["guided"]:
            require(
                row["guide_proof"] in usable,
                "search lacks an earlier verified guiding receipt",
            )
        path = folder / row["dir"]
        receipt = read(path / "RESULT.json")
        subjobs = [j for j in ledger(path) if j["event"] == "enrichment-job"]
        searches.append(
            {
                "entry": row,
                "stop": receipt["optimizer_stop"],
                "wall_ns": receipt["wall_ns"],
                "qualified": receipt["plateau"]["status"] == "qualified",
                "jobs": subjobs,
            }
        )
        jobs.extend(subjobs)
    guided = sum(bool(s["entry"]["guided"]) for s in searches)
    if arm == "unguided":
        require(
            not usable and not guided and not any("guide_sites" in j for j in jobs),
            "guide leaked into control",
        )
    paths = [j for j in jobs if j["kind"] == "paths"]
    stats = {
        "searches": len(searches),
        "guided_searches": guided,
        "search_stops": ",".join(s["stop"] for s in searches),
        "search_wall_s": round(sum(s["wall_ns"] for s in searches) / 1e9, 6),
        "jobs": len(jobs),
        "incomplete_jobs": sum(not j["complete"] for j in jobs),
        "job_work": sum(j["work"] for j in jobs),
        "path_passes": len(paths),
        "first_path_sites": ",".join(
            str(j["first_path_site"]) for j in paths if "first_path_site" in j
        ),
        "top_priority": max((j.get("top_priority", 0) for j in jobs), default=0),
    }
    stats.update({key: sum(j.get(key, 0) for j in jobs) for key in COUNTERS})
    return stats, searches


def collect(trial, arm, folder, a):
    run = folder / "run"
    process = read(folder / "joint.json")
    code = process["returncode"]
    require(code in (0, 3), f"joint exited {code}")
    replay = invoke(
        [sys.executable, "-B", str(REPLAY), str(run), "--larch3", a.larch3],
        folder,
        "replay",
        None,
    )
    require(replay["returncode"] == 0, "external replay rejected the run")
    verified = read(folder / "replay.stdout")
    src = trial["source"]
    require(
        verified["source_file_sha256"] == src["file_sha256"]
        and all(verified[k] == src[k] for k in PINS),
        "source or identity differs from archive",
    )
    require(
        (code == 0) == verified["globally_optimal"], "exit code disagrees with replay"
    )
    result = read(run / "RESULT.json")
    entries = ledger(run)
    profiles = [r for r in entries if r["event"] == "profile"]
    for role, profile in zip(("source", "donor"), profiles[:2]):
        data = trial[role]
        require(
            profile["tree"]
            and profile["total"] == data["total"]
            and profile["actual_ua"] == data["ua"]
            and profile["literal_sha256"] == data["literal_sha256"],
            f"{role} differs from archived literal",
        )
    require(len(profiles) >= 2, "missing source or donor profile")
    proofs = [r for r in entries if r["event"] == "proof"]
    stats, searches = telemetry(run, entries, arm)
    require(result["settings"]["unguided"] == (arm == "unguided"), "wrong arm selected")
    best = result.get("best_checked") or {}
    case = trial["case"]
    expected = EXACT.get(case)
    record = dict(
        case=case,
        repeat=trial["repeat"],
        cpu=trial["cpu"],
        arm=arm,
        position=trial["order"].index(arm) + 1,
        source_total=src["total"],
        donor_total=trial["donor"]["total"],
        status=verified["status"],
        stop=result["stop"],
        lower=verified["lower_bound"],
        upper=verified["upper_bound"],
        gap=verified["gap"],
        expected_exact=expected,
        checked_total=best.get("TOTAL"),
        ua=best.get("actual_UA"),
        proofs=len(proofs),
        replayed=verified["proofs"],
        positive_sites=max((p.get("positive_sites", 0) for p in proofs), default=0),
        proof_work=sum(p["work"] for p in proofs),
        verify_work=sum(p["verify_work"] for p in proofs),
        guide_work=sum(p["guide_work"] for p in proofs),
        guidance_wall_s=round(sum(p["guidance_ns"] for p in proofs) / 1e9, 6),
        best_literal=best.get("literal_sha256"),
        wall_s=round(result["wall_ns"] / 1e9, 6),
        replay_s=replay["elapsed_s"],
        **stats,
    )
    write(
        folder / "metrics.json",
        {"summary": record, "proofs": proofs, "searches": searches},
    )
    if expected is not None:
        require(
            record["lower"] == record["upper"] == expected,
            f"exact control {case} did not close",
        )
    return record


def command(a, trial, arm, run):
    diagnostic = trial["case"] == "d4-proof"
    argv = [
        a.larch3,
        "joint",
        "--source",
        trial["source"]["path"],
        "--donor",
        trial["donor"]["path"],
        "--out",
        str(run),
        "--seconds",
        str(a.seconds),
        "--search-seconds",
        str(a.search_seconds),
        "--proof-work",
        str(12_000_000_000 if diagnostic else a.proof_work),
        "--verify-work",
        str(a.verify_work),
        "--memory-mib",
        str(a.memory_mib),
        "--rounds",
        str(0 if diagnostic else a.rounds),
        "--proof-candidates",
        str(1 if diagnostic else a.proof_candidates),
    ]
    for flag in ("path-work", "spr-seconds", "seed"):
        value = getattr(a, flag.replace("-", "_"))
        if value is not None:
            argv += ["--" + flag, str(value)]
    return argv + (["--unguided"] if arm == "unguided" else [])


def lane(a, cpu, trials):
    # Linux applies affinity to the calling thread. All its children inherit this mask.
    os.sched_setaffinity(0, {cpu})
    rows, failures = [], []
    for trial in trials:
        key = f"{trial['case']}-{trial['repeat']:02}"
        pending = {}
        for arm in trial["order"]:
            folder = a.out / key / arm
            folder.mkdir(parents=True)
            argv = command(a, trial, arm, folder / "run")
            try:
                info = invoke(argv, folder, "joint", a.seconds + 90)
                print(
                    key, arm, "exit", info["returncode"], info["elapsed_s"], flush=True
                )
                pending[arm] = folder
            except (OSError, subprocess.SubprocessError) as exc:
                failures.append({"trial": key, "arm": arm, "reason": str(exc)})
        for arm, folder in pending.items():
            try:
                row = collect(trial, arm, folder, a)
                rows.append(row)
                print(key, arm, "replayed", row["lower"], row["upper"], flush=True)
            except (
                OSError,
                ValueError,
                KeyError,
                TypeError,
                subprocess.SubprocessError,
            ) as exc:
                failures.append({"trial": key, "arm": arm, "reason": str(exc)})
                print(key, arm, exc, file=sys.stderr, flush=True)
    return rows, failures


def differences(rows):
    by_key = {(r["case"], r["repeat"], r["arm"]): r for r in rows}

    def delta(x, y, key):
        return None if None in (x[key], y[key]) else x[key] - y[key]

    for (case, repeat, arm), g in by_key.items():
        u = by_key.get((case, repeat, "unguided"))
        if arm != "guided" or u is None:
            continue
        yield {
            "case": case,
            "repeat": repeat,
            "cpu": g["cpu"],
            "guided_first": g["position"] == 1,
            "guided_searches": g["guided_searches"],
            "control_searches": u["searches"],
            "lower_gain": delta(g, u, "lower"),
            "upper_gain": delta(u, g, "upper"),
            "gap_reduction": delta(u, g, "gap"),
            "checked_gain": delta(u, g, "checked_total"),
            "same_literal": g["best_literal"] == u["best_literal"],
            "guided_incomplete_jobs": g["incomplete_jobs"],
            "control_incomplete_jobs": u["incomplete_jobs"],
            "wall_delta_s": round(g["wall_s"] - u["wall_s"], 6),
        }


def table(path, rows):
    with path.open("x", newline="") as stream:
        if rows:
            writer = csv.DictWriter(stream, fieldnames=list(rows[0]), delimiter="\t")
            writer.writeheader()
            writer.writerows(rows)


def main():
    parser = argparse.ArgumentParser(
        description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter
    )
    parser.add_argument("--larch3", required=True)
    parser.add_argument(
        "--out",
        type=Path,
        required=True,
        help="new directory outside the input archive",
    )
    parser.add_argument("--archive", type=Path, default=ARCHIVE)
    allowed = os.sched_getaffinity(0)
    parser.add_argument(
        "--cpus",
        default=str(min(allowed)),
        help="comma-separated logical CPUs, one lane each",
    )
    parser.add_argument(
        "--cases",
        default=",".join(PANEL),
        help="comma-separated subset, or d4-proof alone",
    )
    parser.add_argument("--repeat", type=int, default=1)
    parser.add_argument("--seconds", type=int, default=120)
    parser.add_argument("--search-seconds", type=int, default=35)
    parser.add_argument("--proof-work", type=int, default=3_600_000_000)
    parser.add_argument("--verify-work", type=int, default=120_000_000_000)
    parser.add_argument("--memory-mib", type=int, default=4096)
    parser.add_argument("--rounds", type=int, default=1)
    parser.add_argument("--proof-candidates", type=int, default=0)
    parser.add_argument("--path-work", type=int)
    parser.add_argument("--spr-seconds", type=int)
    parser.add_argument("--seed", type=int)
    parser.add_argument(
        "--diagnostic", action="store_true", help="add single d4-proof run"
    )
    parser.add_argument(
        "--plan-only",
        action="store_true",
        help="print the input pins and schedule without running",
    )
    a = parser.parse_args()
    binary = shutil.which(a.larch3)
    if not binary:
        parser.error("supply a trusted executable with --larch3")
    a.larch3 = str(Path(binary).resolve())
    a.archive, a.out = a.archive.resolve(), a.out.resolve()
    try:
        cpus = [int(s) for s in a.cpus.split(",")]
    except ValueError:
        parser.error("--cpus must be comma-separated integers")
    if len(cpus) != len(set(cpus)) or not set(cpus) <= allowed:
        parser.error(f"select distinct allowed CPUs from {sorted(allowed)}")
    if a.out.is_relative_to(a.archive) or a.out.exists():
        parser.error("--out must be a fresh directory outside --archive")
    cases = a.cases.split(",")
    if a.diagnostic and "d4-proof" not in cases:
        cases.append("d4-proof")
    if (
        a.repeat < 1
        or len(cases) != len(set(cases))
        or set(cases) - set(PANEL + ["d4-proof"])
    ):
        parser.error(
            "choose a positive repeat count and distinct cases from "
            + ",".join(PANEL + ["d4-proof"])
        )
    trials = []
    for repeat in range(1, a.repeat + 1):
        for i, case in enumerate(cases):
            if case == "d4-proof" and repeat > 1:
                continue
            order = ["guided", "unguided"]
            if (i // len(cpus) + i % len(cpus) + repeat) % 2 == 0:
                order.reverse()
            if case == "d4-proof":
                order = ["diagnostic"]
            trials.append(
                dict(
                    case=case,
                    repeat=repeat,
                    cpu=cpus[i % len(cpus)],
                    order=order,
                    **inputs(a.archive, case),
                )
            )
    pins = {
        str(p): digest(p) for p in (Path(a.larch3), REPLAY, Path(__file__).resolve())
    }
    plan = {
        "settings": {
            k: str(v) if isinstance(v, Path) else v for k, v in vars(a).items()
        },
        "tools_sha256": pins,
        "trials": trials,
    }
    if a.plan_only:
        print(json.dumps(plan, indent=2))
        return 0
    a.out.mkdir(parents=True)
    write(a.out / "PLAN.json", plan)
    rows, failures = [], []
    with ThreadPoolExecutor(max_workers=len(cpus)) as pool:
        tasks = [
            pool.submit(lane, a, cpu, [t for t in trials if t["cpu"] == cpu])
            for cpu in cpus
        ]
        for task in tasks:
            records, errors = task.result()
            rows.extend(records)
            failures.extend(errors)
    rows.sort(key=lambda r: (r["repeat"], cases.index(r["case"]), r["position"]))
    table(a.out / "runs.tsv", rows)
    table(a.out / "paired.tsv", list(differences(rows)))
    pins.update(
        {
            t[role]["path"]: t[role]["file_sha256"]
            for t in trials
            for role in ("source", "donor")
        }
    )
    for path, sha in pins.items():
        if digest(Path(path)) != sha:
            failures.append(
                {"path": path, "reason": "input or tool changed during panel"}
            )
    write(a.out / "failures.json", failures)
    return int(bool(failures))


if __name__ == "__main__":
    sys.exit(main())
