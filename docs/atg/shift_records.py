"""Reopen the strongest receipt and tree owners before repricing projection banks."""

import argparse
import json
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

import construct_records as earlier
from construct_records import encode, history, prior, read, require, sha, tab, table

PREVIOUS = "atg-construct.Ds7nvgQZ"
PIN = "bf86aa62cd8b9f617fb039d32bfb2956681bbb42b6fa77ad680dd2d67cffdc1f"
RELEASE = "4c8085400781417bb29091e55c5247a0b404803f7fe0da401016cb23d1d74dbc"
RUN = "18ca40e4199accae54fb268929badfcc645567a206b44be4719ee84bd21f4abf"
SMALL = ["d2", "d6", "d7", "d8", "d10"]
TRIALS = ["d3", "d4", *SMALL]


def inputs(root):
    path = Path(__file__).with_name("construct_records_intervals.tsv")
    specs = tab(read(path, PIN))
    read(root / PREVIOUS / "records/grade/intervals.tsv", PIN)
    require([s["case"] for s in specs] == history.CASES, "roster")
    require([s["case"] for s in specs if int(s["gap"])] == prior.OPEN, "open set")
    return specs


def baseline(root, binary, out, jobs):
    (out / "logs").mkdir(parents=True)
    (out / "verify.l3").write_text(history.SCRIPT)
    pin = sha(binary.read_bytes())
    specs = inputs(root)
    old = {r["case"]: r for r in earlier.inputs(root)}

    def replay(s):
        records = prior.baseline(root, binary, out, s)
        if s["case"] in ("d1", "d3"):
            ref = old[s["case"]]
            parent = ref["lower_owner"]
            old_result = history.verify(
                root,
                binary,
                out,
                ref,
                parent,
                ref["lower_source_file_sha256"],
                ref["lower_proof_sha256"],
            )
            require(
                old_result["lower"] == int(ref["lower"]) == int(s["lower"]) - 1,
                "regression premise",
            )
            prior.same_source(old_result, records[s["lower_owner"]])
            records[parent] = old_result
        return records

    combined = {}
    with ThreadPoolExecutor(jobs) as pool:
        for batch in pool.map(replay, specs):
            combined.update(batch)
    read(binary, pin)
    data = {"binary": pin, "history": PIN, "owners": combined}
    (out / "base.json").write_bytes(encode(data))
    table(out / "base.tsv", list(combined.values()))
    print("verified historical owners", len(combined), flush=True)
    return combined


def stage(root, out):
    study = root / PREVIOUS / "records"
    pins = json.loads(read(study / "run.json", RUN))["files"]
    old = {r["case"]: r for r in earlier.inputs(root)}
    for spec in inputs(root):
        name = spec["case"]
        if name not in TRIALS:
            continue
        folder = out / name / "inputs"
        folder.mkdir(parents=True)
        for key, filename in [
            ("first/bank.txt", "bank.txt"),
            ("first/source.pb", "source.pb"),
            ("start/points.txt", "points.txt"),
        ]:
            key = name + "/" + key
            raw = read(study / key, pins[key])
            (folder / filename).write_bytes(raw)
        premise = old[name]
        read(folder / "source.pb", spec["lower_source_file_sha256"])
        path = root / premise["lower_owner"] / "proof.txt"
        (folder / "prior.txt").write_bytes(read(path, premise["lower_proof_sha256"]))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("out", type=Path)
    cli.add_argument("--jobs", type=int, default=1)
    args = cli.parse_args()
    root = args.archive.resolve()
    binary = root / PREVIOUS / "sparse/install/bin/larch3"
    read(binary, RELEASE)
    stage(root, args.out)
    baseline(root, binary, args.out, args.jobs)
