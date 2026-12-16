"""Generate one-step native bank continuations, retaining every stronger receipt."""

import argparse
import json
import subprocess
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from time import monotonic

import construct_records_bank as banks
import numpy as np
from construct_records import encode, inputs, read, require, sha
from response_records import CAPS

PREDECESSOR = {
    "start": None,
    "first": "start",
    "second": "first",
    "frozen": "first",
    "third": "second",
}
WIDTH = 16
GROUPS = 24_000
# The d3 pilot refit already verified 7935 using this exact first bank.
PILOT_D3 = "282aee4a3cab0795de51c1c447b8919780fe18471ba87cdfebc873502c5fab20"


def arguments(s, stage):
    prev = PREDECESSOR[stage]
    return [
        "joint",
        "--widen-counter",
        "source.pb",
        s["lower_owner"] + "/proof.txt",
        "proof.txt",
        *map(str, (WIDTH, GROUPS, int(prev is not None), *CAPS)),
        "--bank-out",
        "bank.txt",
        *(["--bank-in", f"../{prev}/bank.txt"] if prev else []),
        "--points",
        "points.txt",
    ]


def parse(folder, spec, stage):
    label, *fields = (folder / "stdout").read_text().split()
    raw = dict(x.split("=", 1) for x in fields)
    require(label == "widen" and len(raw) == len(fields), "report")
    status, stop = raw.pop("status"), raw.pop("stop")
    v = {k: int(x) for k, x in raw.items()}
    require(
        (v["width"], v["group_limit"], v["rounds"])
        == (WIDTH, GROUPS, int(stage != "start")),
        "rounds",
    )
    require(
        v["work"]
        == sum(v[x + "_work"] for x in ("intake", "discovery", "replay", "write"))
        <= CAPS[0]
        and v["peak_bytes"] <= CAPS[1],
        "meter",
    )
    proof, bank = folder / "proof.txt", folder / "bank.txt"
    require(
        v["published"] == int(proof.exists())
        and v["bank_published"] == int(bank.exists()),
        "publication",
    )
    if status == "unresolved":
        require(
            not proof.exists()
            and "lower" not in v
            and stop in ("work_limit", "memory_limit", "deadline"),
            "unexpected stop",
        )
    else:
        require(status == "verified" and stop == "none", "failure")
        require(
            v["best_lower"] == v["lower"] >= v["prior"] == int(spec["lower"]), "prior"
        )
        require(int(v["lower"] > v["prior"]) == v["published"], "strict improvement")
        require(v["bank_bytes"] == bank.stat().st_size, "bank bytes")
        require(
            v["candidate_bytes"] == (proof.stat().st_size if proof.exists() else 0),
            "proof bytes",
        )
        require(
            v["write_work"] == v["bank_bytes"] + v["candidate_bytes"], "write meter"
        )
    return {"status": status, "stop": stop, **v}


def goal(s, stage, before, previous):
    target = max(int(s["lower"]), previous.get("lower", 0))
    if s["case"] == "d3" and stage in ("second", "third"):
        if stage == "second":
            require(
                sha((before / "bank.txt").read_bytes()) == PILOT_D3,
                "different d3 pilot",
            )
        target = max(target, 7935)
    return target


def prices(study, s, stage):
    name = s["case"]
    prev = PREDECESSOR[stage]
    original = study / "inputs" / name
    if stage in ("start", "frozen"):
        return (original / "points.txt").read_bytes(), {"kind": "fixed"}
    before = study / name / prev
    previous = parse(before, s, prev)
    if previous["status"] != "verified":
        return None, {"kind": "no-bank"}
    target = goal(s, stage, before, previous)
    bank = banks.load(before / "bank.txt")
    if stage == "first":
        fresh = banks.seed(bank, original, target)
        state = {"kind": "restored", "target_status": "found", "objective": target}
    else:
        previous_points = banks.decode((before / "points.txt").read_bytes(), b"POINTS2")
        seed = 120725 + int(name[1:]) + (100 if stage == "third" else 0)
        fresh, state = banks.regenerate(bank, target, previous_points, seed)
        if fresh is None:
            return None, state
    require(np.all(bank.verify(fresh) >= target), "new points")
    return banks.wire(fresh), {"target": target, **state}


def trial(root, study, binary, s, stage):
    name = s["case"]
    begin = monotonic()
    folder = study / name / stage
    folder.mkdir(parents=True)
    wire, stats = prices(study, s, stage)
    stats["generation_seconds"] = monotonic() - begin
    (folder / "generation.json").write_bytes(encode(stats))
    if wire is None:
        print(name, stage, "unresolved", stats, flush=True)
        return
    cmd = arguments(s, stage)
    premise = read(root / cmd[3], s["lower_proof_sha256"])
    source = read(root / s["lower_owner"] / "source.pb", s["lower_source_file_sha256"])
    (folder / "source.pb").write_bytes(source)
    (folder / "points.txt").write_bytes(wire)
    (folder / "argv.json").write_bytes(encode(cmd))
    (folder / "producer").write_text(sha(binary.read_bytes()) + "\n")
    cmd[3] = str(root / cmd[3])
    start = monotonic()
    proc = subprocess.run(
        [binary, *cmd], cwd=folder, capture_output=True, timeout=560, check=False
    )
    (folder / "stdout").write_bytes(proc.stdout)
    (folder / "stderr").write_bytes(proc.stderr)
    (folder / "elapsed").write_text(str(monotonic() - start) + "\n")
    require(
        proc.returncode == 0 and not proc.stderr,
        (name, stage, proc.returncode, proc.stderr),
    )
    require(premise == (root / cmd[3]).read_bytes(), "changed basis")
    v = parse(folder, s, stage)
    print(
        name,
        stage,
        v["status"],
        v.get("lower"),
        v["bank_rows"],
        v["work"],
        stats,
        flush=True,
    )


def run(root, study, binary, stages, jobs):
    pin = sha(binary.read_bytes())
    specs = sorted(
        (s for s in inputs(root) if int(s["gap"])),
        key=lambda s: [3, 4, 1, 7, 8, 2, 6, 10].index(int(s["case"][1:])),
    )
    require(
        json.loads((study / "base.json").read_bytes())["owners"], "unverified inputs"
    )
    with ThreadPoolExecutor(jobs) as pool:
        for stage in stages:
            jobs_now = [
                pool.submit(trial, root, study, binary, s, stage) for s in specs
            ]
            for f in jobs_now:
                f.result()
    read(binary, pin)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("out", type=Path)
    cli.add_argument("binary", type=Path)
    cli.add_argument(
        "--stages", nargs="+", choices=list(PREDECESSOR), default=list(PREDECESSOR)
    )
    cli.add_argument("--jobs", type=int, default=1)
    args = cli.parse_args()
    run(
        args.archive.resolve(),
        args.out.resolve(),
        args.binary.resolve(),
        args.stages,
        args.jobs,
    )
