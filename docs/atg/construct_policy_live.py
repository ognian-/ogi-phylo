"""Exploratory paired native proof attempts before and after a constructive commit."""

import argparse
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

from adapt_grade_branch import check_proofs
from frontier_actions import digest, invoke, ledger, read, require, table
from geo_actions import affinity
from survive_predict import read_rows


def cases(q):
    for seed, ids, m in (
        (7719312, ["test-049", "test-056"], "lookahead"),
        (7719313, ["test-037", "test-000"], "wide"),
    ):
        roster = {
            r["case"]: r for r in read_rows(q / "policy" / str(seed) / "roster.tsv")
        }
        for name in ids:
            yield roster[name], m


def pay(q, row, m, cap, keep, cpu, check):
    root = (
        q
        / "policy/live"
        / row["seed"]
        / row["case"]
        / str(cap)
        / ("retain" if keep else "single")
    )
    install = q / "final/install"
    binary = install / "bin/larch3"
    run = root / "run"
    budget = cap * 1000000
    args = [
        binary,
        "joint",
        "--shared-grammar",
        "--source",
        row["source"],
        "--grammar-snapshot",
        row["snapshot"],
        "--out",
        run,
        "--construct",
        m,
        "--unguided",
        "--rounds",
        "0",
        "--proof-candidates",
        "0",
        "--seconds",
        "120",
        "--proof-work",
        str(budget),
        "--proof-total-work",
        str(budget * (1 + int(keep))),
        "--verify-work",
        "500000000",
        "--proof-preflight",
    ]
    if keep:
        args.append("--construct-retain")
    replay = [
        sys.executable,
        "-B",
        install / "share/larch3/larch3_joint_replay.py",
        run,
        "--larch3",
        binary,
    ]
    if not check:
        root.mkdir(exist_ok=True, parents=True)
    for name, cmd, ok in (("solve", args, (0, 3)), ("check", replay, (0,))):
        path = root / (name + ".json")
        if not check and not path.exists():
            invoke(root, cmd, cpu, name, ok)
        call = read(path)
        require(
            call["returncode"] in ok
            and call["argv"][-len(cmd) + 1 :] == list(map(str, cmd[1:])),
            "call",
        )
    events = ledger(run)
    receipt = read(root / "check.stdout")
    commits = [e for e in events if e["event"] == "commit"]
    proofs = [e for e in events if e["event"] == "proof"]
    require(
        len(commits) == 2
        and len(proofs) == 1 + int(keep)
        and commits[1]["reason"] == "construct"
        and digest(run / "import/COMMIT.txt") == row["commit"]
        and receipt["scope"] == "all_topologies",
        "live sequence",
    )
    owners = {e["snapshot"]: e for e in commits}
    for r in receipt["evidence"]:
        if (
            r["snapshot"] == commits[0]["snapshot"]
            and r["witness_file_sha256"] == row["literal"]
        ):
            require(
                digest(run / r["dir"] / "witness.pb") == row["literal"],
                "imported owner",
            )
            owners[r["snapshot"]] = {**commits[0], "witness_sha256": row["literal"]}
    check_proofs(run, proofs, owners, receipt)
    require(
        all(
            p["proof_allowance"] == budget and p["work"] <= budget and p["verified"]
            for p in proofs
        ),
        "proof budget",
    )
    if keep:
        require(
            proofs[0]["reason"] == "pre_construct"
            and proofs[0]["snapshot"] == commits[0]["snapshot"],
            "missing previous owner",
        )
    require(proofs[-1]["snapshot"] == commits[1]["snapshot"], "missing current owner")
    return {
        "seed": row["seed"],
        "case": row["case"],
        "method": m,
        "cap": cap,
        "keep": int(keep),
        "before": commits[0]["total"],
        "admission": commits[1]["total"],
        "previous_lower": proofs[0]["lower_bound"] if keep else "",
        "current_lower": proofs[-1]["lower_bound"],
        "lower": receipt["lower_bound"],
        "upper": receipt["upper_bound"],
        "work": sum(e["work"] for e in proofs),
        "verify_work": sum(e["verify_work"] for e in proofs),
        "commit": commits[1]["commit_sha256"],
        "receipt": digest(root / "check.stdout"),
    }


def execute(q, cpus, check):
    jobs = [
        (r, m, c, k) for r, m in cases(q) for c in (3, 12, 48) for k in (True, False)
    ]

    def lane(i):
        return [pay(q, *job, cpus[i], check) for job in jobs[i :: len(cpus)]]

    with ThreadPoolExecutor(max_workers=len(cpus)) as pool:
        rows = [r for group in pool.map(lane, range(len(cpus))) for r in group]
    rows.sort(key=lambda r: (r["seed"], r["case"], r["cap"], r["keep"]))
    for single, retained in zip(rows[::2], rows[1::2]):
        require(
            all(
                single[k] == retained[k]
                for k in (
                    "seed",
                    "case",
                    "cap",
                    "before",
                    "admission",
                    "current_lower",
                    "upper",
                    "commit",
                )
            ),
            "different intervention",
        )
    path = q / "policy/live.tsv"
    table(path, rows, check=check or path.exists())
    print(len(rows), digest(path))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--cpus", required=True)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    execute(args.archive.resolve(), affinity(args.cpus), args.check)
