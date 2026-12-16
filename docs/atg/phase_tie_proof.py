"""Cross post-admission DAGs and literal witnesses on divergent paid moves."""

import argparse
import shutil
import subprocess
from collections import Counter
from concurrent.futures import ThreadPoolExecutor
from itertools import product
from pathlib import Path

from frontier_actions import digest, read, require, table
from survive_predict import read_rows

ARMS = ("ordered", "lookahead")
CAPS = (3, 12, 48)


def representatives(q):
    for seed, folder in [
        (7719310, "ties-7719310"),
        (7719311, "ties-7719311"),
        (7719312, "ties"),
    ]:
        seen = set()
        for row in read_rows(q / folder / "admissions.tsv"):
            uid = f"{seed}/{row['case']}/{row['code']}"
            if int(row["ordered"]) <= int(row["lookahead"]) or uid in seen:
                continue
            seen.add(uid)
            arms = q / folder / row["case"] / row["action"]
            for tag in ARMS:
                require(
                    digest(arms / tag / "check.stdout") == row[tag + "_sha256"],
                    "receipt",
                )
            yield uid, arms, row


def fields(text, command):
    (line,) = [s for s in text.splitlines() if s.startswith(command + " S ")]
    return dict(word.split("=", 1) for word in line.split()[2:])


def run(q, job, check):
    (uid, arms, row), cap, s, w = job
    path = q / "crossed" / uid / str(cap) / f"{s}{w}"
    binary = q / "final/install/bin/larch3"
    source = arms / ARMS[s]
    witness = arms / ARMS[w]
    target = read(source / "check.stdout")
    if not check:
        path.mkdir(parents=True, exist_ok=True)
    for folder, name in [(source, "source.pb"), (witness, "witness.pb")]:
        original = folder / "run/proof-000000" / name
        if not check and not (path / name).exists():
            shutil.copyfile(original, path / name)
        require(digest(path / name) == digest(original), "basis")

    def submit(statement):
        script = 'load(S,"source.pb");\nload(W,"witness.pb");\n' + statement + ";\n"
        return subprocess.run(
            [binary, "--script", "-"],
            input=script,
            text=True,
            capture_output=True,
            check=True,
            cwd=path,
            timeout=90,
        ).stdout

    proof = path / "proof.txt"
    budget = cap * 1_000_000
    if not check and not proof.exists():
        out = submit(f"topology_certify(S,W,{budget},2411598993,60000)")
        with proof.open("x") as stream:
            stream.write(out)
    h = fields(proof.read_text(), "topology_certify")
    v = fields(
        submit('topology_verify(S,W,"proof.txt",500000000,2411598993,60000)'),
        "topology_verify",
    )
    require(v["status"] == "verified" and v["accepted"] == "1", "replay")
    require(
        h["scope"] == "all_topologies"
        and int(h["work_limit"]) == budget
        and int(h["work"]) <= budget,
        "scope",
    )
    require(
        all(target[k] == h[k] for k in ("observations_sha256", "reference_sha256")),
        "observations",
    )
    require(all(h[k] == v[k] for k in ("lower_bound", "upper_bound")), "endpoints")
    source_total = int(h["source_total"])
    if h["chart_exact"] == "1":
        require(source_total == int(row[ARMS[s]]), "exact chart differs from admission")
    require(
        int(v["upper_bound"]) == min(source_total, int(row[ARMS[w]])),
        "incumbent differs from best available",
    )
    if s == w and cap == 12:
        require(
            int(v["lower_bound"]) == target["lower_bound"]
            and v["upper_bound"] == row[ARMS[w]],
            "restart",
        )
    return {
        "uid": uid,
        "action": row["action"],
        "cap": cap,
        "source": s,
        "witness": w,
        "lower": int(v["lower_bound"]),
        "upper": int(v["upper_bound"]),
        "chart_exact": h["chart_exact"],
        "source_total": source_total,
        "incumbent": h["incumbent"],
        "structural": h["structural_lower"],
        "multiblock": h["multiblock_lower"],
        "stop": h["stop"],
        "work": h["work"],
        "sha256": digest(proof),
    }


def study(q, jobs, check):
    cases = list(representatives(q))
    tasks = list(product(cases, CAPS, range(2), range(2)))
    with ThreadPoolExecutor(max_workers=jobs) as pool:
        out = list(pool.map(lambda job: run(q, job, check), tasks))
    table(q / "crossed/summary.tsv", out, check or (q / "crossed/summary.tsv").exists())
    for cap in CAPS:
        effects = Counter()
        for uid, _, _ in cases:
            a, b, c, d = [
                r["lower"] for r in out if r["uid"] == uid and r["cap"] == cap
            ]
            effects[(a != c or b != d, a != b or c != d, (d > a) - (d < a))] += 1
            if len({a, b, c, d}) > 1:
                print(uid, cap, a, b, c, d)
        print(cap, effects)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--jobs", type=int, default=5)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    study(args.archive.resolve(), args.jobs, args.check)
