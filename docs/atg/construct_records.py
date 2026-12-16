"""Reopen the incumbent endpoints and stage the last restored point study."""

import argparse
import csv
import json
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

import phase_points
from next_records import encode, history, prior, read, require, sha, table
from phase_records import CONTROL, DIRECTED, RESTORED, point_file
from response_records import inventory

PREVIOUS = "atg-directed.LnrCh2No"
PIN = "6863a7d8c7e7cf7c0fc5045bdfbdf3f1738dd3ea37a2afef9c5246afd8e87f49"
BINARY = "aaaa4aa3032bcf5258addcbd590caac2b430dd4227eb5d2c95072396d50b3f62"
RUN = "2dc04c93922fdbf2da3d2c55af46a7850e0fb4a16ae6deb857326112b3d5ded5"


def tab(raw):
    return list(csv.DictReader(raw.decode().splitlines(), delimiter="\t"))


def inputs(root):
    path = Path(__file__).with_name("phase_records_intervals.tsv")
    specs = tab(read(path, PIN))
    read(root / PREVIOUS / "records/grade/intervals.tsv", PIN)
    require([s["case"] for s in specs] == history.CASES, "roster")
    require([s["case"] for s in specs if int(s["gap"])] == prior.OPEN, "open set")
    return specs


def baseline(root, binary, out, jobs):
    specs = inputs(root)
    (out / "logs").mkdir(parents=True)
    (out / "verify.l3").write_text(history.SCRIPT)
    pin = sha(binary.read_bytes())

    def replay(s):
        return prior.baseline(root, binary, out, s)

    records = {}
    with ThreadPoolExecutor(jobs) as pool:
        for batch in pool.map(replay, specs):
            records.update(batch)
    read(binary, pin)
    data = {"binary": pin, "history": PIN, "owners": records}
    (out / "base.json").write_bytes(encode(data))
    table(out / "base.tsv", list(records.values()))
    print("verified historical owners", len(records), flush=True)
    return records


def old_controls(root):
    study = root / PREVIOUS / "records"
    manifest = json.loads(read(study / "run.json", RUN))
    require(inventory(study) == manifest["files"], "prior study changed")
    old = tab((study / "grade/trials.tsv").read_bytes())
    records = {(r["case"], r["mode"]): r for r in old if r["phase"] == "record"}
    return records


def initial(root, s, controls):
    name = s["case"]
    prev = root / PREVIOUS
    mode = RESTORED if name in prior.COLD else DIRECTED
    control = controls[name, mode]
    conflict = controls[name, CONTROL]
    raw = point_file(prev / "records", name, mode)
    for r in (control, conflict):
        require(
            r["prior"] == r["lower"] == s["lower"]
            and r["prior_sha256"] == s["lower_proof_sha256"]
            and r["input_owner"] == s["lower_owner"]
            and r["status"] == "verified"
            and r["published"] == "0",
            "historical comparator",
        )
    require(control["points_sha256"] == sha(raw), "historical prices")
    extra = {}
    if name in prior.COLD:
        kind = "complete" if name == "d1" else "feasible"
        archive = prev / "points" / kind
        payload = (archive / (name + ".json")).read_bytes()
        index = tab((prev / "records/restored/inputs.tsv").read_bytes())
        meta = next(r for r in index if r["case"] == name)
        require(sha(payload) == meta["source_sha256"], "occurrence source")
        basis = json.loads(payload)
        require(
            basis["receipt"] == s["lower_proof_sha256"] and basis["case"] == name,
            "restored point basis",
        )
        point = phase_points.decode(basis["points"][0])
        extra = {k: v for k, v in point.items() if isinstance(k, tuple)}
        seed = [int(x) for x in raw.splitlines()[1].split()]
        require(
            {i + 1: x for i, x in enumerate(seed) if x}
            == {k: v for k, v in point.items() if isinstance(k, int)},
            "restored site coordinates",
        )
    summary = {
        "case": name,
        "mode": mode,
        "lower": int(s["lower"]),
        "conflicts_work": int(conflict["work"]),
        "counter_work": int(control["work"]),
        "counter_calls": int(control["rounds"]),
        "points": sha(raw),
        "occurrences": len(extra),
    }
    labels = [[*k, v] for k, v in sorted(extra.items())]
    return raw, encode(labels), summary


def stage(root, out, jobs):
    binary = root / PREVIOUS / "final/install/bin/larch3"
    read(binary, BINARY)
    controls = old_controls(root)
    rows = []
    for s in inputs(root):
        if not int(s["gap"]):
            continue
        wire, labels, summary = initial(root, s, controls)
        path = out / "inputs" / s["case"]
        path.mkdir(parents=True)
        (path / "points.txt").write_bytes(wire)
        (path / "labels.json").write_bytes(labels)
        rows.append(summary)
    table(out / "controls.tsv", rows)
    baseline(root, binary, out, jobs)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("out", type=Path)
    cli.add_argument("--jobs", type=int, default=1)
    args = cli.parse_args()
    stage(args.archive.resolve(), args.out.resolve(), args.jobs)
