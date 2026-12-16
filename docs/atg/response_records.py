"""Matched native C3 and C3/G4 discovery, replay and record comparison.

From the checkout run
python3 -B docs/atg/response_records.py ../ogi-phylo-results OUT --binary build/larch3
with a new OUT directory. With --verify, first check archive pins, then
rebuild and replay every file in a temporary directory, including ties.
"""

import argparse
import csv
import json
import subprocess
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

import diverge_records as prior
import flow_records as history
from diverge_records import encode, table
from flow_records import read, require, sha

HISTORY = "9afb3e28961189cc28cbf3208fc488cc5d3bdb991fa89a3ec6c135e1740fccbb"
CONTROLS = "46d2d4bc21f2ffc7db0a80402f9978b0ecd963b93424ccacf2ca10a9d04a42ca"
CAPS = (120_000_000_000, 4 << 30, 480_000)
MODES = {"control": "--widen", "joint": "--widen-shapes"}
SIZES = {"tips4": 512, "tips5": 256, "tips6": 48, "tips7": 6}


def inputs(archive, out, jobs):
    pinned = read(Path(__file__).with_name("diverge_intervals.tsv"), HISTORY)
    read(archive / prior.ROOT / "records/intervals.tsv", HISTORY)
    specs = list(csv.DictReader(pinned.decode().splitlines(), delimiter="\t"))
    require([s["case"] for s in specs] == history.CASES, "roster")
    require([s["case"] for s in specs if int(s["gap"])] == prior.OPEN, "open set")
    controls = read(archive / Path(prior.ROOT).parent / "final/repeated.tsv", CONTROLS)
    old = list(csv.DictReader(controls.decode().splitlines(), delimiter="\t"))
    frozen = {(r["case"], r["phase"]): r for r in old}
    require(len(frozen) == len(old) == len(prior.OPEN) + len(prior.COLD), "pairs")
    (out / "logs").mkdir(parents=True)
    (out / "verify.l3").write_text(history.SCRIPT)
    verifier = archive / history.STABLE
    read(verifier, history.STABLE_PIN)

    def replay(spec):
        return prior.old_pass(archive, verifier, out, [spec])

    baseline = {}
    with ThreadPoolExecutor(jobs) as pool:
        for batch in pool.map(replay, specs):
            baseline.update(batch)
    return specs, frozen, baseline


def ingredients(proof):
    """Count direct payments and cut dependencies only in accepted files."""
    shapes = set()
    support = set()
    q_cuts = 0
    q_paid = 0
    sizes = {k: 0 for k in range(4, 8)}
    if proof.exists():
        with proof.open("rb") as stream:
            for line in stream:
                if not line.startswith(b"topology_certify_hybrid S "):
                    continue
                row = dict(x.split("=", 1) for x in line.decode().split()[2:])
                if row["kind"] not in ("q", "g"):
                    continue
                columns = [int(x.split(":")[0]) for x in row["terms"].split(",")]
                if row["kind"] == "q":
                    shapes.add(int(row["ordinal"]))
                    q_paid += int(row["n"]) > 0
                    k = int(row["index"])
                    sizes[k] += 1
                    support.update(columns[k:])
                else:
                    q_cuts += bool(shapes.intersection(columns))
    return {
        "q_rows": len(shapes),
        "q_paid": q_paid,
        "q_cuts": q_cuts,
        "q_sites": len(support),
        **{f"q{k}": v for k, v in sizes.items()},
    }


def one(archive, binary, out, key, spec, phase, mode, old, baseline, restart=None):
    case = spec["case"]
    tag = f"{phase}/{case}/{mode}"
    folder = out / tag
    folder.mkdir(parents=True)
    owner = f"{key}/{tag}"
    if phase == "native" or restart:
        start = restart or spec["lower_owner"]
        premise = archive / start / "proof.txt"
    else:
        start = prior.COLD[case][0]
        premise = archive / start / "certify.stdout"
    previous = baseline[start]
    literal = previous["source_file_sha256"]
    source = read(premise.parent / "source.pb", literal)
    proof = read(premise, previous["proof_sha256"])
    (folder / "source.pb").write_bytes(source)
    limits = (10, 1, 1) if restart else prior.LIMITS[phase]
    command = [
        "joint",
        MODES["joint" if mode in SIZES else mode],
        "source.pb",
        str(premise),
        "proof.txt",
        *map(str, (*limits, *CAPS)),
    ]
    if mode in SIZES:
        command.extend(["--panels", mode[-1], str(12 if restart else SIZES[mode])])
    with tempfile.TemporaryDirectory() as work:
        # Use private bytes even if another run is inspecting the archive.
        staged = Path(work) / "premise.txt"
        staged.write_bytes(proof)
        log = command.copy()
        log[3] = str(premise.relative_to(archive))
        (folder / "argv.json").write_bytes(encode(log))
        command[3] = str(staged)
        result = subprocess.run(
            [binary, *command],
            cwd=folder,
            capture_output=True,
            timeout=540,
            check=False,
        )
    (folder / "stdout").write_bytes(result.stdout)
    (folder / "stderr").write_bytes(result.stderr)
    require(result.returncode == 0, (tag, result.returncode, result.stderr))
    label, *fields = result.stdout.decode().split()
    info = dict(x.split("=", 1) for x in fields)
    require(label == "widen" and len(fields) == len(info), tag)
    status, stop = info.pop("status"), info.pop("stop")
    v = {k: int(x) for k, x in info.items()}
    if status == "unresolved":
        require(
            stop in ("work_limit", "memory_limit", "deadline")
            and not v["published"]
            and "lower" not in v
            and mode != "control",
            tag + " unexpected stop",
        )
        # A stopped search contributes no evidence. The previous receipt
        # still has a separate replay, and the full charge remains visible.
        v["lower"] = previous["lower"]
        v.setdefault("prior", previous["lower"])
    else:
        require(status == "verified" and stop == "none", tag)
    require((v["width"], v["group_limit"], v["rounds"]) == limits, tag)
    require(
        v["work"]
        == sum(v[x + "_work"] for x in ("intake", "discovery", "replay", "write"))
        <= CAPS[0]
        and v["peak_bytes"] <= CAPS[1],
        tag + " meter",
    )
    receipt = folder / "proof.txt"
    require(v["published"] == int(receipt.exists()), tag + " publication")
    require(v["prior"] == previous["lower"], tag + " premise")
    read(folder / "source.pb", literal)
    digest = None
    checked = None
    if receipt.exists():
        digest = sha(receipt.read_bytes())
        checked = history.verify(out, binary, out, spec, tag, literal, digest)
        checked["owner"] = owner
        prior.same_source(checked, previous)
        require(
            checked["lower"] == v["lower"] >= v["prior"]
            and checked["version"] == 5
            and int(checked["hybrid_prime"]) == v["prime"]
            and receipt.stat().st_size == v["candidate_bytes"] == v["write_work"],
            tag + " replay",
        )
    else:
        require(v["lower"] == v["prior"] and not v["write_work"], tag + " fallback")
    if mode == "control" and not restart:
        require(
            v["lower"] == int(old["lower"])
            and v["published"] == int(old["published"])
            and (digest or "") == old["proof_sha256"],
            tag + " differs from frozen endpoint or recipe",
        )
    evidence = ingredients(receipt)
    require(not evidence["q_rows"] or mode != "control", tag)
    if mode in SIZES:
        require(evidence["q_rows"] == evidence["q" + mode[-1]], tag)
    bound = checked or previous
    print(
        tag,
        bound["lower"],
        evidence["q_rows"],
        "shape rows",
        v["work"],
        "work",
        flush=True,
    )
    return {
        "case": case,
        "phase": phase,
        "mode": mode,
        "status": status,
        "stop": stop,
        "input_owner": start,
        "verified_owner": bound["owner"],
        "history": int(spec["lower"]),
        "best_tree": int(spec["upper"]),
        "gain_history": bound["lower"] - int(spec["lower"]),
        "gain_start": bound["lower"] - previous["lower"],
        "prior_sha256": previous["proof_sha256"],
        "proof_sha256": digest,
        "independent_work": checked["work"] if checked else None,
        **evidence,
        **v,
    }, checked


def inventory(out):
    return {
        str(path.relative_to(out)): sha(path.read_bytes())
        for path in sorted(out.rglob("*"))
        if path.is_file() and path.name != "run.json"
    }


def study(archive, binary, out, key, jobs):
    pin = sha(binary.read_bytes())
    specs, frozen, baseline = inputs(archive, out, jobs)
    tasks = [
        (spec, phase, mode)
        for spec in specs
        if spec["case"] in prior.OPEN
        for phase in ("native", "cold")
        if phase == "native" or spec["case"] in prior.COLD
        for mode in MODES
    ]
    require(len(tasks) == len(frozen) * 2, "incomplete comparison")
    paired_end = len(tasks)
    tasks.extend(
        (spec, "native", mode)
        for mode in SIZES
        for spec in specs
        if spec["case"] in prior.COLD
    )

    def trial(task):
        spec, phase, mode = task
        control = frozen[(spec["case"], phase)]
        return one(archive, binary, out, key, spec, phase, mode, control, baseline)

    # Start large combined jobs first. Keep report order independent of
    # completion order and any differences in time spent on small cases.
    def priority(index):
        spec, phase, mode = tasks[index]
        if mode in SIZES:
            return 3
        if phase == "native" and spec["case"] in prior.COLD:
            return 0 if mode == "joint" else 1
        return 2

    with ThreadPoolExecutor(jobs) as pool:
        future = {
            i: pool.submit(trial, tasks[i])
            for i in sorted(range(len(tasks)), key=priority)
        }
        results = [future[i].result() for i in range(len(tasks))]
    rows = [r for r, _ in results]
    candidates = [c for _, c in results if c]
    fields = dict.fromkeys(k for row in rows for k in row)
    table(out / "trials.tsv", [{**fields, **r} for r in rows])
    table(out / "receipts.tsv", [*baseline.values(), *candidates])
    paired = []
    for i in range(0, paired_end, 2):
        a, b = rows[i : i + 2]
        require(
            a["prior_sha256"] == b["prior_sha256"]
            and a["case"] == b["case"]
            and a["phase"] == b["phase"]
            and a["mode"] == "control"
            and b["mode"] == "joint",
            "mismatched premises",
        )
        paired.append(
            {
                **{k: a[k] for k in ("case", "phase", "prior", "history")},
                "control": a["lower"],
                "joint": b["lower"],
                "delta": b["lower"] - a["lower"],
                "gain_history": b["gain_history"],
                "control_work": a["work"],
                "joint_work": b["work"],
                "stop": b["stop"],
                **{k: v for k, v in b.items() if k.startswith("q")},
            }
        )
    table(out / "pairs.tsv", paired)
    intervals = [
        prior.consolidate(
            s, baseline, [c for c in candidates if c["case"] == s["case"]]
        )
        for s in specs
    ]
    table(out / "intervals.tsv", intervals)
    read(binary, pin)
    read(archive / history.STABLE, history.STABLE_PIN)
    manifest = {
        "historical_verifier": history.STABLE_PIN,
        "producer_and_replay": pin,
        "history": HISTORY,
        "control_recipes": CONTROLS,
        "pairs": len(paired),
        "size_trials": len(tasks) - paired_end,
        "unresolved": sum(r["status"] != "verified" for r in rows),
        "historical_replays": len(baseline),
        "new_replays": len(candidates),
        "strict_gains": {
            x["case"]: x["improvement"] for x in intervals if x["improvement"]
        },
        "files": inventory(out),
    }
    (out / "run.json").write_bytes(encode(manifest))
    print({k: v for k, v in manifest.items() if k != "files"})
    return manifest


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    parser.add_argument("out", type=Path)
    parser.add_argument("--binary", type=Path, required=True)
    parser.add_argument("--jobs", type=int, choices=range(1, 9), default=4)
    parser.add_argument("--verify", action="store_true")
    args = parser.parse_args()
    archive = args.archive.resolve()
    out = args.out.resolve()
    binary = args.binary.resolve()
    key = str(out.relative_to(archive)) if out.is_relative_to(archive) else "."
    if args.verify:
        expected = json.loads((out / "run.json").read_bytes())
        require(inventory(out) == expected["files"], "archive changed")
        with tempfile.TemporaryDirectory() as temporary:
            actual = study(archive, binary, Path(temporary), key, args.jobs)
            require(actual == expected, "rerun differs")
        print("Verified all archived receipt and report bytes.")
    else:
        out.mkdir(parents=True)
        study(archive, binary, out, key, args.jobs)


if __name__ == "__main__":
    main()
