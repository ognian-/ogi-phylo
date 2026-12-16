"""Reprice terminal owners after a fresh online run under a separate 3M receipt."""

import argparse
import shutil
import subprocess
from collections import defaultdict
from concurrent.futures import ThreadPoolExecutor
from itertools import product
from pathlib import Path

from frontier_actions import digest, read, require, table
from geo_actions import affinity
from phase_tie_proof import fields
from resume_policy_plan import PLAN
from resume_policy_run import PROOF, launch, location

AUDIT_LIMIT = 500_000_000


def endpoints(q, owners):
    """Deduplicate identical source and literal bytes, never by score."""
    out = defaultdict(list)
    for r, m, k in product(owners, PLAN["schedules"], PLAN["slices"]):
        root = location(q, r, m, k)
        run = root / "run"
        receipt = read(root / "check.stdout")
        res = read(run / "RESULT.json")
        grammar = res["grammar"]
        src = run / grammar["snapshot"] / "source.pb"
        tree = run / "witness.pb"
        sha = digest(src)
        literal = digest(tree)
        score = receipt["best_checked"]["TOTAL"]
        require(
            sha == grammar["source_sha256"]
            and literal == receipt["best_checked"]["file_sha256"]
            and score == res["best_checked"]["TOTAL"]
            and receipt["scope"] == "all_topologies"
            and receipt["observations_sha256"] == r["alignment"]
            and receipt["reference_sha256"] == r["reference"],
            "input basis",
        )
        key = (r["case"], sha, literal)
        out[key].append(
            {
                "case": r["case"],
                "method": m,
                "slice": k,
                "score": score,
                "source_total": grammar["total"],
                "source": str(src),
                "tree": str(tree),
                "owner_sha": sha,
                "literal_sha": literal,
                "prior": r["lower"],
                "live_lower": receipt["lower_bound"],
                "alignment": r["alignment"],
                "reference": r["reference"],
            }
        )
    return out


def certify(base, exe, key, rows, cpu, check):
    case, sha, literal = key
    r = rows[0]
    folder = base / "terminal" / case / (sha + "-" + literal)
    if not check:
        folder.mkdir(exist_ok=True, parents=True)
    for name, field, target in (
        ("source.pb", "source", sha),
        ("witness.pb", "tree", literal),
    ):
        path = folder / name
        if not check and not path.exists():
            shutil.copyfile(r[field], path)
        require(digest(path) == target, "owner change")

    def submit(statement):
        request = 'load(S,"source.pb");\nload(W,"witness.pb");\n' + statement + ";\n"
        return subprocess.run(
            ["taskset", "-c", str(cpu), exe, "--script", "-"],
            cwd=folder,
            text=True,
            capture_output=True,
            check=True,
            timeout=90,
            input=request,
        ).stdout

    proof = folder / "proof.txt"
    if not check and not proof.exists():
        text = submit(f"topology_certify(S,W,{PROOF},2411598993,60000)")
        with proof.open("x") as stream:
            stream.write(text)
    h = fields(proof.read_text(), "topology_certify")
    verify = folder / "verify.stdout"
    text = submit(f'topology_verify(S,W,"proof.txt",{AUDIT_LIMIT},2411598993,60000)')
    if not check and not verify.exists():
        with verify.open("x") as stream:
            stream.write(text)
    require(verify.read_text() == text, "changed replay")
    v = fields(text, "topology_verify")
    accepted = v["status"] == "verified" and v["accepted"] == "1"
    require(accepted or v["status"] == "unresolved", "rejection")
    require(
        h["scope"] == "all_topologies"
        and int(h["work_limit"]) == PROOF
        and int(h["work"]) <= PROOF
        and int(v["work"]) <= AUDIT_LIMIT
        and h["observations_sha256"] == r["alignment"]
        and h["reference_sha256"] == r["reference"],
        "verification",
    )
    if accepted:
        require(
            all(h[k] == v[k] for k in ("lower_bound", "upper_bound"))
            and int(v["upper_bound"]) == min(int(h["source_total"]), r["score"]),
            "endpoint",
        )
        if h["chart_exact"] == "1":
            require(int(h["source_total"]) == r["source_total"], "chart mismatch")
    return [
        {
            **row,
            "representative": int(i == 0),
            "copies": len(rows),
            "terminal_lower": v["lower_bound"] if accepted else "",
            "terminal_upper": v["upper_bound"] if accepted else "",
            "terminal_status": v["status"],
            "production": h["work"],
            "verification": v["work"],
            "proof": str(proof),
            "proof_sha": digest(proof),
            "verification_sha": digest(verify),
        }
        for i, row in enumerate(rows)
    ]


def execute(q, cpus, check):
    root = q / "policy/fresh"
    install = Path(read(root / "launch.json")["install"])
    owners = launch(q, install, "fresh", True)
    tasks = list(endpoints(q, owners).items())
    print(len(tasks), "distinct terminal owners", flush=True)

    def lane(i):
        return [
            r
            for key, rows in tasks[i :: len(cpus)]
            for r in certify(root, install / "bin/larch3", key, rows, cpus[i], check)
        ]

    with ThreadPoolExecutor(max_workers=len(cpus)) as pool:
        out = [r for group in pool.map(lane, range(len(cpus))) for r in group]
    out.sort(key=lambda r: (r["case"], r["method"], r["slice"]))
    path = root / "terminal.tsv"
    table(path, out, check=check or path.exists())
    print(len(out), "terminal repricings", digest(path))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--cpus", required=True)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    execute(args.archive.resolve(), affinity(args.cpus), args.check)
