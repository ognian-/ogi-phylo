"""Price fixed-owner and retained-owner certificates on matched admission bytes."""

import argparse
import itertools
import shutil
import subprocess
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

from construct_policy_freeze import PLAN
from construct_policy_run import installation
from frontier_actions import digest, require, table
from phase_tie_proof import fields
from survive_predict import read_rows


def costs(roster):
    """Deduplicate byte-identical evaluations. Keep separate owners in every row."""
    for case, values in itertools.groupby(roster, lambda r: r["case"]):
        owners = {r["method"]: r for r in values}
        require(set(owners) == set(PLAN["arms"]), "missing arm")
        old = owners["ordered"]
        new = min((owners[m] for m in PLAN["arms"]), key=lambda r: int(r["arrival"]))
        for cap in (3, 12, 24, 48):
            pairs = [(owners[m], owners[m]) for m in PLAN["arms"]]
            if new is not old and cap == 12:
                pairs.extend([(old, new), (new, old)])
            tasks = {}
            for s, w in pairs:
                key = (s["source_sha"], w["witness_sha"])
                tasks.setdefault(key, []).append((s, w))
            for i, group in enumerate(tasks.values()):
                yield case, cap, i, group


def proof(q, seed, task, check):
    case, cap, i, group = task
    root = q / "policy" / str(seed)
    here = root / "certify" / case / str(cap) / str(i)
    s, w = group[0]
    if not check:
        here.mkdir(exist_ok=True, parents=True)
    for name, row in (("source", s), ("witness", w)):
        file = name + ".pb"
        own = root / case / row["method"] / "run" / row["admission"] / file
        if not check and not (here / file).exists():
            shutil.copyfile(own, here / file)
        require(
            digest(own) == row[name + "_sha"] == digest(here / file), "altered owner"
        )

    def submit(statement):
        script = 'load(S,"source.pb");\nload(W,"witness.pb");\n' + statement + ";\n"
        r = subprocess.run(
            [installation(q, seed) / "bin/larch3", "--script", "-"],
            input=script,
            cwd=here,
            text=True,
            capture_output=True,
            timeout=90,
            check=True,
        )
        return r.stdout

    proof_file = here / "proof.txt"
    budget = cap * 1000000
    if not check and not proof_file.exists():
        out = submit(f"topology_certify(S,W,{budget},2411598993,60000)")
        with proof_file.open("x") as stream:
            stream.write(out)
    h = fields(proof_file.read_text(), "topology_certify")
    verification = here / "verify.stdout"
    if check or not verification.exists():
        out = submit('topology_verify(S,W,"proof.txt",500000000,2411598993,60000)')
        if not check:
            with verification.open("x") as stream:
                stream.write(out)
        require(out == verification.read_text(), "changed verifier response")
    v = fields(verification.read_text(), "topology_verify")
    require(
        h["scope"] == "all_topologies"
        and int(h["work_limit"]) == budget
        and int(h["work"]) <= budget,
        "scope",
    )
    require(
        h["observations_sha256"] == s["alignment"] == w["alignment"]
        and h["reference_sha256"] == s["reference"] == w["reference"],
        "basis",
    )
    accepted = v["status"] == "verified" and v["accepted"] == "1"
    require(accepted or v["status"] == "unresolved", "rejected certificate")
    if accepted:
        require(
            all(h[k] == v[k] for k in ("lower_bound", "upper_bound")),
            "changed endpoints",
        )
        if h["chart_exact"] == "1":
            require(int(s["arrival"]) == int(h["source_total"]), "source total")
        require(
            int(v["upper_bound"]) == min(int(h["source_total"]), int(w["arrival"])),
            "witness mismatch",
        )
    rows = []
    for a, b in group:
        if accepted and cap == 3 and a is b and a["floor"]:
            require(
                a["floor"] == v["lower_bound"] and a["upper"] == v["upper_bound"],
                "3M restart",
            )
        rows.append(
            {
                "seed": seed,
                "case": case,
                "candidate_id": a["candidate_id"],
                "method": a["method"],
                "witness": b["method"],
                "cap": cap,
                "lower": v["lower_bound"] if accepted else "",
                "upper": v["upper_bound"] if accepted else "",
                "status": v["status"],
                "chart_exact": h["chart_exact"],
                "source_total": h["source_total"],
                "structural": h["structural_lower"],
                "multiblock": h["multiblock_lower"],
                "work": h["work"],
                "verify_work": v["work"],
                "owner_path": str(here.relative_to(root)),
                "sha256": digest(proof_file),
                "verify_sha": digest(verification),
                "source_sha": a["source_sha"],
                "witness_sha": b["witness_sha"],
            }
        )
    return rows


def execute(q, seed, jobs, check):
    root = q / "policy" / str(seed)
    tasks = list(costs(read_rows(root / "history.tsv")))
    rows = []
    with ThreadPoolExecutor(max_workers=jobs) as pool:
        for i, group in enumerate(
            pool.map(lambda task: proof(q, seed, task, check), tasks), 1
        ):
            rows.extend(group)
            if i % 64 == 0:
                print(seed, i, len(tasks), flush=True)
    for name, cross in (("proof", False), ("cross", True)):
        subset = [r for r in rows if (r["method"] != r["witness"]) == cross]
        path = root / (name + ".tsv")
        table(path, subset, check=check or path.exists())
        print(seed, name, len(subset), digest(path), flush=True)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument(
        "--seeds", type=int, nargs="+", default=[PLAN["held"], *PLAN["train"]]
    )
    cli.add_argument("--jobs", type=int, default=3)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    for seed in args.seeds:
        execute(args.archive.resolve(), seed, args.jobs, args.check)
