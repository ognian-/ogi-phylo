"""Audit a path suspension, its physical prefix and metered grammar snapshots."""

import argparse
import json
import random
from pathlib import Path
from tempfile import TemporaryDirectory

from joint_cli import check_literal, invoke, replay
from repl import require
from window_cli import REGION, checked, events, fixture


def run(exe, root):
    rng = random.Random(0)

    def sequence():
        return bytes(rng.choice(b"AC") for _ in range(36))

    data = fixture(
        root, "input", (REGION[0], sequence(), [sequence() for _ in range(9)])
    )

    def solve(name, *extra, cap=16000000, invalid=False):
        target = root / name
        command = [
            exe,
            "joint",
            "--source",
            data[0],
            "--out",
            target,
            "--shared-grammar",
            "--unguided",
            "--rounds",
            "1",
            "--slice-jobs",
            "1",
            "--path-work",
            "3000000",
            "--proof-candidates",
            "0",
            "--proof-work",
            "1000",
            "--online-work",
            str(cap),
            *extra,
        ]
        invoke(command, root, 2 if invalid else 3)
        if invalid:
            require(not target.exists(), "invalid call opened a chart")
            return
        summary = json.loads((target / "RESULT.json").read_text())
        replay(exe, target, summary)
        require(
            check_literal(target / "witness.pb", summary)[0]
            == summary["best_checked"]["TOTAL"],
            "witness",
        )
        require(
            summary["online_used"] <= summary["online_work"] == cap, "budget exceeded"
        )
        (job,) = [
            e
            for e in events(target / "search-000000")
            if e["event"] == "enrichment-job"
        ]
        require(job["work"] <= summary["settings"]["producer_limit"], job)
        return target, summary, job

    def trial(name, *extra, cap=16000000):
        return solve(name, "--paths-after", "0", *extra, cap=cap)

    _, _, base = trial("base")
    folder, summary, job = trial("resume", "--path-step", "400000")
    earlier = folder / "search-000000/prefix-000001.pb"
    require(
        0 < job["step_work"] <= 400000
        and job["step_resumed"]
        and job["step_saved"]
        and not job["step_reused"]
        and job["step_gain"] == 1,
        job,
    )
    require(checked(data, earlier) == job["input_TOTAL"] - 1, "unverified first offer")
    require(
        job["offered_TOTAL"] == base["offered_TOTAL"] < checked(data, earlier)
        and job["work"] == base["work"]
        and job["publication_work"]
        == base["publication_work"] + job["step_publication"],
        job,
    )

    early, _, job = trial("stop", "--path-step", "800000")
    require(
        job["stop"] == "step_harvest"
        and not job["step_resumed"]
        and job["step_reused"]
        and job["step_work"] == job["work"] <= 800000
        and job["step_gain"] >= 2,
        job,
    )
    require(
        checked(data, early / "search-000000/prefix-000001.pb") == job["offered_TOTAL"],
        job,
    )
    require(
        not (early / "search-000000/enrichment-000001.pb").exists(),
        "paid twice for prefix",
    )
    _, _, job = trial("empty", "--path-step", "1")
    require(
        job["step_resumed"] and not job["step_saved"] and job["work"] == base["work"],
        job,
    )
    _, _, job = trial("short", cap=1000000)
    require(job["work"] < base["work"], "ignored producer limit")

    _, _, limited = solve("feedback", "--paths-after", "adaptive", cap=1000000)
    require(
        limited["path_position"] == 0
        and limited["path_ceiling"] == 3000000
        and limited["work"] <= limited["allowance"] < limited["path_ceiling"],
        limited,
    )
    adaptive(exe, root, data)

    # An untrusted summary cannot change a reserve or a checkpoint charge.
    path = folder / "RESULT.json"
    initial = path.read_bytes()
    summary["online_used"] -= 1
    path.write_text(json.dumps(summary))
    replay(exe, folder, None)
    path.write_bytes(initial)
    log = folder / "LEDGER.jsonl"
    rows = list(events(folder))
    next(r for r in rows if r["event"] == "commit")["online_used"] += 1
    log.write_text("".join(json.dumps(r) + "\n" for r in rows))
    replay(exe, folder, None)

    for i, opts in enumerate(
        (
            ("--path-step", "0"),
            ("--path-step", "3000000"),
            ("--path-step", "1", "--paths-after", "off"),
            ("--construct", "neutral"),
            ("--proof-total-work", "9000000"),
            ("--proof-total-work", "5000000", "--verify-total-work", "5000000"),
        )
    ):
        solve("bad" + str(i), *opts, invalid=True)
    solve("zero", cap=0, invalid=True)


def adaptive(exe, root, data):
    """Keep the live order and path quotes across three slice partitions."""
    baseline = None
    for jobs in (1, 2, 8):
        out = root / f"adaptive{jobs}"
        invoke(
            [
                exe,
                "joint",
                "--source",
                data[0],
                "--out",
                out,
                "--shared-grammar",
                "--unguided",
                "--rounds",
                str(8 // jobs),
                "--slice-jobs",
                str(jobs),
                "--paths-after",
                "adaptive",
                "--path-work",
                "3000000",
                "--proof-candidates",
                "0",
                "--proof-work",
                "1000",
            ],
            root,
            3,
        )
        summary = json.loads((out / "RESULT.json").read_text())
        replay(exe, out, summary)
        require(checked(data, out / "witness.pb") == 92, "adaptive endpoint")
        trace = []
        for folder in sorted(out.glob("search-*")):
            for row in events(folder):
                if row["event"] != "enrichment-job":
                    continue
                if row["kind"] == "paths":
                    require(row["work"] <= row["allowance"] == row["path_ceiling"], row)
                trace.append(
                    tuple(
                        row[k]
                        for k in (
                            "kind",
                            "input_TOTAL",
                            "path_position",
                            "path_ceiling",
                            "previous_path_gain",
                            "work",
                        )
                    )
                )
        require(len(trace) == 8 and (baseline is None or baseline == trace), trace)
        require(
            [row[:-1] for row in trace[:4]]
            == [
                ("paths", 97, 0, 3000000, 0),
                ("paths", 95, 0, 600000, 2),
                ("pure", 94, 1, 3000000, 1),
                ("paths", 94, 1, 3000000, 1),
            ],
            trace,
        )
        baseline = trace


def regional(exe, root):
    """Force an unfinished regional batch, a checked exchange and a capped exchange."""
    shape = "a"
    for i in range(1, 13):
        shape = shape, chr(97 + i)

    def case(seed, cap):
        rng = random.Random(seed)

        def sequence():
            return bytes(rng.choice(b"AC") for _ in range(14))

        name = f"regional{seed}-{cap}"
        data = fixture(root, name, (shape, sequence(), [sequence() for _ in range(13)]))
        out = root / name
        invoke(
            [
                exe,
                "joint",
                "--source",
                data[0],
                "--out",
                out,
                "--shared-grammar",
                "--unguided",
                "--proof-work",
                "1000",
                "--rounds",
                "12",
                "--slice-jobs",
                "4",
                "--path-work",
                "30000",
                "--online-release",
                "--online-work",
                str(cap),
            ],
            root,
            3,
        )
        summary = json.loads((out / "RESULT.json").read_bytes())
        replay(exe, out, summary)
        require(
            summary["online_used"] <= cap
            and checked(data, out / "witness.pb") == summary["best_checked"]["TOTAL"],
            "budgeted witness",
        )
        jobs = []
        for folder in sorted(out.glob("search-*")):
            for e in events(folder):
                if e["event"] == "enrichment-job":
                    require(e["work"] <= e["allowance"], e)
                    jobs.append(e)
                if e["event"] == "enrichment-offer":
                    require(checked(data, Path(e["path"])) == e["TOTAL"], e)
        return out, jobs

    out, jobs = case(0, 4000000)
    require(
        any(
            j["kind"] == "regional"
            and not j["complete"]
            and j["offers"]
            and j["trials"]
            for j in jobs
        ),
        "lost the checked regional prefix",
    )
    rows = list(events(out))
    transfer = next(r for r in rows if r["event"] == "online-transfer")
    transfer["producer_limit"] += 1
    transfer["intake_reserve"] -= 1
    (out / "LEDGER.jsonl").write_text("".join(json.dumps(r) + "\n" for r in rows))
    replay(exe, out, None)

    out, jobs = case(4, 4000000)
    require(
        any(
            j["kind"] == "exchange" and j["verified"] and j["exchange_inputs"] > 1
            for j in jobs
        ),
        "missing real donor exchange",
    )
    for folder in sorted(out.glob("search-*")):
        rows = list(events(folder))
        job = next((r for r in rows if r.get("kind") == "exchange"), None)
        if job:
            job["allowance"] -= 1
            (folder / "LEDGER.jsonl").write_text(
                "".join(json.dumps(r) + "\n" for r in rows)
            )
            replay(exe, out, None)
            break

    _, jobs = case(4, 1500000)
    require(
        any(
            j["kind"] == "exchange"
            and j["work"]
            and not j["verified"]
            and not j["complete"]
            and not j["offers"]
            for j in jobs
        ),
        "unpaid exchange",
    )


if __name__ == "__main__":
    cli = argparse.ArgumentParser()
    cli.add_argument("binary", type=Path)
    with TemporaryDirectory() as temp:
        exe = cli.parse_args().binary.resolve()
        run(exe, Path(temp))
        regional(exe, Path(temp))
