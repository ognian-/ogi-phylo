"""Pay a fresh proof on an affordable winning tree and preserve any stronger earlier owner."""

import argparse
import sys
from pathlib import Path

from alternatives_panel_generate import OLD
from alternatives_panel_order import inputs, parts
from alternatives_panel_pay import assemble, settle
from alternatives_panel_plan import ARMS
from alternatives_panel_rescue import cases
from construct_panel_donors import call, seal
from frontier_actions import digest, ledger, read, require, table
from geo_actions_grade import replay
from reach_panel_runs import pin
from realize_actions import SESSION
from response_work import intake
from survive_predict import read_rows

PRODUCTION = (64_000, 96_000, 128_000, 256_000, 512_000, 1_000_000, 3_000_000)
LIMIT = 256_000_000


def charge(q, base, spec, witness, score, work, cpu, check):
    """Use only the winning literal as a fresh source, preserving all observation identities."""
    install = q.parent / OLD / "release/install"
    exe = install / "bin/larch3"
    verifier = install / "share/larch3/larch3_joint_replay.py"
    run = base / "run"
    args = [
        exe,
        "joint",
        "--shared-grammar",
        "--source",
        witness,
        "--out",
        run,
        "--unguided",
        "--rounds",
        0,
        "--slice-jobs",
        2,
        "--seed",
        788039,
        "--proof-candidates",
        0,
        "--seconds",
        300,
        "--proof-work",
        work,
        "--proof-total-work",
        work,
        "--verify-work",
        1000000,
        "--verify-total-work",
        1000000,
        "--proof-preflight",
    ]
    solve = call(base, args, cpu, "solve", (0, 3), check)
    seen = call(
        base,
        [sys.executable, "-B", verifier, run, "--larch3", exe],
        cpu,
        "check",
        (0,),
        check,
    )
    events = ledger(run)
    result = read(run / "RESULT.json")
    receipt = read(base / "check.stdout")
    commits = [e for e in events if e["event"] == "commit"]
    attempts = replay(run, events, commits, result, receipt)
    require(
        len(commits) == len(attempts) == 1
        and receipt["scope"] == "all_topologies"
        and receipt["observations_sha256"] == spec["alignment"]
        and receipt["reference_sha256"] == spec["reference"]
        and digest(run / "source.pb") == digest(witness)
        and receipt["best_checked"]["TOTAL"] == score
        and result["profile_work"] == intake(run, events, commits)
        and result["fresh_proof_work"] <= work
        and result["fresh_verify_work"] <= 1000000,
        "terminal receipt or cost",
    )
    bill = sum(commits[0][k] for k in SESSION) + sum(
        result[k] for k in ("profile_work", "fresh_proof_work", "fresh_verify_work")
    )
    return {
        "case": spec["case"],
        "tree": digest(witness),
        "source": str(witness),
        "cap": work,
        "lower": receipt["lower_bound"] or "",
        "status": attempts[0]["stop"],
        "bill": bill,
        "production": result["fresh_proof_work"],
        "verification": result["fresh_verify_work"],
        "folder": str(base),
        "receipt": digest(base / "check.stdout"),
        "proof": str(run / attempts[0]["dir"] / "proof.txt")
        if receipt["lower_bound"]
        else "",
        "solve_cpu": solve["cpu_s"],
        "check_cpu": seen["cpu_s"],
    }


def routes(root, spec, original, supplement):
    c = spec["case"]
    key = lambda arm: (int(original[c, arm, "step0"][0]["score"]), arm)
    start = int(spec["admission"])
    initial = parts(spec)
    opening = ARMS[:2]
    two, _ = assemble(spec, original, 0, 0, opening, (), initial)
    spent = two[-1]["checkpoints"][-1]["native"]
    previous = two[-2]["checkpoints"][-1]["native"]
    require(
        spent < LIMIT < spent + (spent - previous), "inapplicable repeat preemption"
    )
    yield "stop", settle(two, start, LIMIT)
    for guard, x in supplement.items():
        rank = tuple(sorted(ARMS, key=key))
        for name, survivors in (
            ("leader", rank[:1]),
            ("price", rank[:2]),
            ("all", rank),
        ):
            calls, _ = assemble(spec, x, 0, 0, ARMS, survivors, initial)
            result = settle(calls, start, LIMIT)
            require(result["used"] <= LIMIT - 5_000_000, "insufficient terminal margin")
            yield guard + "-" + name, result


def run(q, cpu, check):
    root = q / "panel"
    base = root / "rescue"
    pin(base / "audit.json")
    seal(
        base / "final-start.json",
        [
            base / "audit.json",
            Path(__file__),
            Path(__file__).with_name("alternatives_panel_order.py"),
        ],
        check,
    )
    original = inputs(root)
    states = read_rows(base / "checkpoints.tsv")
    supplement = {"small": {}, "defer": {}}
    for r in read_rows(base / "segments.tsv"):
        key = r["case"], r["arm"], r["segment"]
        supplement[r["guard"]][key] = (
            r,
            [
                p
                for p in states
                if (p["case"], p["arm"], p["segment"]) == key
                and p["guard"] == r["guard"]
            ],
        )
    data = []
    attempts = {}
    for spec in cases(q):
        c = spec["case"]
        for name, d in routes(root, spec, original, supplement):
            source = Path(d["witness"])
            sha = digest(source)
            for work in (0, *PRODUCTION):
                bill = 0
                new = 0
                proof = d["proof"]
                old = int(d["lower"] or 0)
                if work:
                    key = c, sha, work
                    if key not in attempts:
                        folder = base / "final" / c / sha / str(work)
                        attempts[key] = charge(
                            q, folder, spec, source, d["score"], work, cpu, check
                        )
                    row = attempts[key]
                    bill = row["bill"]
                    new = int(row["lower"] or 0)
                    if new > old:
                        proof = row["proof"]
                require(
                    d["used"] + bill <= LIMIT and max(old, new) <= d["score"],
                    "terminal overrun",
                )
                data.append(
                    {
                        "case": c,
                        "mode": name,
                        "cap": work,
                        "price": d["score"],
                        "witness": str(source),
                        "jobs": d["jobs"],
                        "before": old or "",
                        "new": new or "",
                        "lower": max(old, new) or "",
                        "proof": proof,
                        "search": d["used"],
                        "charge": bill,
                        "work": d["used"] + bill,
                    }
                )
        print(c, len(attempts), flush=True)
    for filename, rows in (("literal", list(attempts.values())), ("routes", data)):
        file = base / (filename + ".tsv")
        table(file, rows, check=check or file.exists())
    seal(
        base / "final.json",
        [base / "final-start.json", base / "literal.tsv", base / "routes.tsv"],
        check,
    )


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("q", type=Path)
    p.add_argument("--cpu", type=int, default=0)
    p.add_argument("--check", action="store_true")
    args = p.parse_args()
    run(args.q.resolve(), args.cpu, args.check)
