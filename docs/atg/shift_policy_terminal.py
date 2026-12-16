"""Issue a separate terminal all-topology receipt after each live continuation."""

import argparse
import shutil
import subprocess
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

from frontier_actions import digest, require, table
from geo_actions import affinity
from phase_tie_proof import fields
from shift_policy_audit import inspect
from shift_policy_run import POS, admit, installation, purchase


def certify(q, root, spec, row, check):
    path = root / "terminal"
    snap = root / "run" / row["terminal"]
    if not check:
        path.mkdir(exist_ok=True)
    for name in ("source", "witness"):
        original = snap / (name + ".pb")
        target = path / original.name
        if not check and not target.exists():
            shutil.copyfile(original, target)
        require(
            digest(target) == digest(original) == row[name + "_sha"], "terminal owner"
        )

    def submit(statement):
        script = 'load(S,"source.pb");\nload(W,"witness.pb");\n' + statement + ";\n"
        r = subprocess.run(
            [installation(q) / "bin/larch3", "--script", "-"],
            input=script,
            cwd=path,
            text=True,
            capture_output=True,
            timeout=90,
            check=True,
        )
        return r.stdout

    proof = path / "proof.txt"
    if not check and not proof.exists():
        out = submit("topology_certify(S,W,3000000,2411598993,60000)")
        with proof.open("x") as stream:
            stream.write(out)
    h = fields(proof.read_text(), "topology_certify")
    output = path / "verify.stdout"
    out = submit('topology_verify(S,W,"proof.txt",500000000,2411598993,60000)')
    if not check and not output.exists():
        with output.open("x") as stream:
            stream.write(out)
    require(out == output.read_text(), "changed verification")
    v = fields(out, "topology_verify")
    require(
        h["scope"] == "all_topologies"
        and int(h["work_limit"]) == 3000000
        and int(h["work"]) <= 3000000
        and int(v["work"]) <= 500000000,
        "scope or work",
    )
    require(
        h["observations_sha256"] == spec["alignment"]
        and h["reference_sha256"] == spec["reference"],
        "basis",
    )
    accepted = v["status"] == "verified" and v["accepted"] == "1"
    require(accepted or v["status"] == "unresolved", "rejected receipt")
    if accepted:
        require(
            all(h[k] == v[k] for k in ("lower_bound", "upper_bound")),
            "changed endpoints",
        )
        if h["chart_exact"] == "1":
            require(row["score"] == int(h["source_total"]), "source total")
        require(
            int(v["upper_bound"]) == min(int(h["source_total"]), row["score"]),
            "terminal witness",
        )
    return {
        **row,
        "terminal_lower": v["lower_bound"] if accepted else "",
        "terminal_upper": v["upper_bound"] if accepted else "",
        "terminal_status": v["status"],
        "terminal_production": h["work"],
        "terminal_verification": v["work"],
        "terminal_exact": h["chart_exact"],
        "proof_sha": digest(proof),
        "verification_sha": digest(output),
    }


def execute(q, cpus, check):
    tasks = [(r, m) for r in admit(q, True) for m in POS]

    def lane(i):
        rows = []
        for r, m in tasks[i :: len(cpus)]:
            root = q / "policy/runs" / r["case"] / m
            receipt = inspect(root, r, m, purchase(q, r, m, cpus[i], True))
            rows.append(certify(q, root, r, receipt, check))
            if len(rows) % 24 == 0:
                print(i, len(rows), flush=True)
        return rows

    with ThreadPoolExecutor(max_workers=len(cpus)) as pool:
        out = [r for group in pool.map(lane, range(len(cpus))) for r in group]
    out.sort(key=lambda r: (r["case"], r["method"]))
    path = q / "policy/history.tsv"
    table(path, out, check=check or path.exists())
    print(len(out), digest(path), flush=True)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--cpus", required=True)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    execute(args.archive.resolve(), affinity(args.cpus), args.check)
