"""Fixed follow-up searches after the three unrestricted joint donor plans."""

import argparse
import json
import re
import subprocess
import sys
import time
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path

import numpy as np
from overlap_trials import check, same, sha, table

ARMS = ("native", "volume-0", "volume-1")
SETTINGS = [
    "--unguided",
    "--rounds",
    "2",
    "--slice-jobs",
    "1",
    "--proof-candidates",
    "0",
    "--proof-work",
    "250000",
    "--seconds",
    "120",
    "--search-seconds",
    "16",
    "--seed",
    "788039",
]


def save(path, data):
    same(path, json.dumps(data, sort_keys=True, indent=2) + "\n")


def sample(directory):
    return [
        json.loads(s) for s in (directory / "LEDGER.jsonl").read_text().splitlines()
    ]


def execute(task):
    archive, install, job = task
    folder = archive / "follow" / job["case"] / job["arm"]
    folder.mkdir(exist_ok=True, parents=True)
    dst = folder / "run"
    exe = install / "bin/larch3"
    paths = [archive / p for p in job["files"]]
    cmd = [
        exe,
        "joint",
        "--shared-grammar",
        "--source",
        paths[0],
        "--out",
        dst,
        *SETTINGS,
    ]
    for path in paths[1:]:
        cmd += ["--donor", path]
    verify = [
        sys.executable,
        "-B",
        install / "share/larch3/larch3_joint_replay.py",
        dst,
        "--larch3",
        exe,
    ]
    for label, argv, allowed in (("solve", cmd, (0, 3)), ("verify", verify, (0,))):
        pin = folder / (label + ".json")
        if not pin.exists():
            start = time.monotonic_ns()
            result = subprocess.run(argv, check=False, capture_output=True, timeout=240)
            elapsed = time.monotonic_ns() - start
            (folder / f"{label}.out").write_bytes(result.stdout)
            (folder / f"{label}.err").write_bytes(result.stderr)
            save(
                pin,
                {
                    "code": result.returncode,
                    "args": list(map(str, argv)),
                    "ns": elapsed,
                },
            )
        if json.loads(pin.read_text())["code"] not in allowed:
            return job["case"], job["arm"], label + " failed"
    return job["case"], job["arm"], "verified"


def launch(out, install, workers):
    folder = out / "follow"
    folder.mkdir(exist_ok=True)
    jobs = []
    for case in sorted((out / "trials").glob("ternary-*")):
        for arm in ARMS:
            files = [case / f"{j}.pb" for j in range(3)] + sorted(
                (case / "joint" / arm).glob("offer-*.pb")
            )
            check(len(files) in (5, 6), "wrong slate")
            jobs.append(
                {
                    "case": case.name,
                    "arm": arm,
                    "files": {str(p.relative_to(out)): sha(p) for p in files},
                }
            )
    plan = {
        "exe": sha(install / "bin/larch3"),
        "replay": sha(install / "share/larch3/larch3_joint_replay.py"),
        "settings": SETTINGS,
        "jobs": jobs,
    }
    save(folder / "plan.json", plan)
    with ProcessPoolExecutor(max_workers=workers) as pool:
        for status in pool.map(execute, [(out, install, j) for j in jobs]):
            print(*status, flush=True)


def audit(out, job):
    folder = out / "follow" / job["case"] / job["arm"]
    dst = folder / "run"

    def read(path):
        return json.loads(path.read_text())

    solve, rel = read(folder / "solve.json"), read(folder / "verify.json")
    check(solve["code"] in (0, 3) and rel["code"] == 0, "unsuccessful process")
    result, proof = read(dst / "RESULT.json"), read(folder / "verify.out")
    for field in (
        "observations_sha256",
        "reference_sha256",
        "grammar",
        "lower_bound",
        "upper_bound",
        "gap",
        "status",
    ):
        check(result[field] == proof[field], field)
    check(result["best_checked"]["TOTAL"] == proof["best_checked"]["TOTAL"], "literal")
    check(
        sha(dst / "witness.pb") == proof["best_checked"]["file_sha256"], "literal hash"
    )
    check(
        not result["deferred_donors"]
        and not result["pending"]
        and result["settings"]["unguided"]
        and result["settings"]["slice_jobs"] == 1,
        "policy",
    )
    for i, (name, key) in enumerate(job["files"].items()):
        path = dst / (f"donor-{i - 1:06}.pb" if i else "source.pb")
        check(sha(path) == key == sha(out / name), "changed ordered input")
    docs = sample(dst)
    commits = [q for q in docs if q["event"] == "commit"]
    searches = [q for q in docs if q["event"] == "search"]
    payments = [q for q in docs if q["event"] == "proof"]
    n = len(job["files"])
    check(
        len(commits) == proof["grammar_commits"] == n + 2
        and len(searches) == result["searches"] == 2,
        "commits",
    )
    check(
        len(payments) == proof["proofs"]
        and all(q["verified"] and not q["guided"] for q in payments),
        "proof replay",
    )
    check(
        all(
            q["seed"] == 788039 + j and not q["guided"] for j, q in enumerate(searches)
        ),
        "search protocol",
    )
    accepted = commits[n - 1]
    previous = out / "trials" / job["case"] / "joint" / job["arm"]
    check(
        accepted["source_sha256"] == sha(previous / "source.pb"), "changed donor state"
    )
    final = commits[-1]
    meter = sum(
        final[key]
        for key in (
            "chart_work",
            "trace_work",
            "producer_work",
            "membership_work",
            "publication_work",
        )
    )
    meter += result["profile_work"] + result["price_work"] + result["recovery_work"]
    meter += sum(q["work"] + q["verify_work"] + q["guide_work"] for q in payments)
    return {
        "case": job["case"],
        "arm": job["arm"],
        "donors": n - 3,
        "initial": accepted["total"],
        "first": searches[0]["total"],
        "terminal": result["best_checked"]["TOTAL"],
        "floor": result["lower_bound"],
        "upper": result["upper_bound"],
        "gap": result["gap"],
        "proofs": proof["proofs"],
        "jobs": final["jobs"],
        "chart": final["chart_work"],
        "action_chart": accepted["chart_work"] - commits[2]["chart_work"],
        "admission": accepted["membership_work"] - commits[2]["membership_work"],
        "profile": result["profile_work"],
        "producer": final["producer_work"],
        "work": meter,
        "solve_ns": solve["ns"],
        "replay_ns": rel["ns"],
    }


def report(out, install):
    folder = out / "follow"
    plan = json.loads((folder / "plan.json").read_text())
    check(
        sha(install / "bin/larch3") == plan["exe"]
        and sha(install / "share/larch3/larch3_joint_replay.py") == plan["replay"]
        and plan["settings"] == SETTINGS,
        "changed inputs",
    )
    rows = [audit(out, job) for job in plan["jobs"]]
    table(folder / "rows.tsv", rows)
    roster = {r["case"] for r in rows}
    keys = [key for key in rows[0] if key not in ("case", "arm")]
    by_arm = {
        arm: sorted([r for r in rows if r["arm"] == arm], key=lambda q: q["case"])
        for arm in ARMS
    }
    check(
        all([r["case"] for r in batch] == sorted(roster) for batch in by_arm.values()),
        "missing founder",
    )
    summaries = [
        {"arm": arm, **{k: sum(r[k] for r in batch) for k in keys}}
        for arm, batch in by_arm.items()
    ]
    table(folder / "sums.tsv", summaries)
    ids = np.random.default_rng(11611).integers(0, len(roster), (10000, len(roster)))
    effects = []
    for arm in ARMS[1:]:
        for key in keys:
            delta = np.array(
                [
                    a[key] - b[key]
                    for a, b in zip(by_arm[ARMS[0]], by_arm[arm], strict=True)
                ],
                dtype=np.int64,
            )
            lo, hi = np.quantile(delta[ids].sum(axis=1), [0.025, 0.975])
            effects.append(
                {
                    "arm": arm,
                    "metric": key,
                    "saving": int(delta.sum()),
                    "low": lo,
                    "high": hi,
                    "lower": int((delta > 0).sum()),
                    "same": int((delta == 0).sum()),
                    "higher": int((delta < 0).sum()),
                }
            )
    table(folder / "effects.tsv", effects)
    for row in summaries:
        print(row)


def compare(out, reference):
    """Compare two complete replays, allowing time fields to change length."""
    for path in (
        "volume.json",
        "tiny.json",
        "native.tsv",
        "volume-0.tsv",
        "volume-1.tsv",
        "cross.tsv",
        "native_stress.tsv",
        "volume_cli.tsv",
        "follow/plan.json",
    ):
        check((out / path).read_bytes() == (reference / path).read_bytes(), path)

    def proofs(root, job):
        run = root / "follow" / job["case"] / job["arm"] / "run"
        for event in sample(run):
            if event["event"] == "proof":
                text = (run / event["dir"] / "proof.txt").read_bytes()
                yield (
                    len(text),
                    re.sub(
                        rb"(first_floor_ns|elapsed_ns|millis_limit)=\d+", rb"\1=*", text
                    ),
                )

    rows = []
    plan = json.loads((out / "follow" / "plan.json").read_text())
    for job in plan["jobs"]:
        a = audit(reference, job)
        b = audit(out, job)
        for key in a.keys() - {"solve_ns", "replay_ns", "work"}:
            check(a[key] == b[key], (job["case"], key))
        delta = 0
        for x, y in zip(proofs(reference, job), proofs(out, job), strict=True):
            check(x[1] == y[1], "proof content changed beyond timing")
            delta += y[0] - x[0]
        check(b["work"] - a["work"] == 2 * delta, "changed work")
        rows.append(
            {
                "case": a["case"],
                "arm": a["arm"],
                "proofs": a["proofs"],
                "byte_delta": delta,
                "work_delta": b["work"] - a["work"],
            }
        )
    table(out / "follow" / "comparison.tsv", rows)
    print("verified rerun", len(rows), sum(r["proofs"] for r in rows))


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("archive", type=Path)
    p.add_argument("install", type=Path)
    p.add_argument("--jobs", type=int, choices=(1, 2, 3), default=3)
    p.add_argument("--report", action="store_true")
    p.add_argument("--compare", type=Path)
    args = p.parse_args()
    if not args.report:
        launch(args.archive.resolve(), args.install.resolve(), args.jobs)
    report(args.archive.resolve(), args.install.resolve())
    if args.compare:
        compare(args.archive.resolve(), args.compare.resolve())
