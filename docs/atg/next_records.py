"""Generate and independently replay matched native C3 and conflict trials."""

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
from response_records import CAPS

HISTORY = "5111a5f65e167fb37f18214991228b6aa276edd729267e5f6ca379428711237d"
BASE = "atg-adapt.WyorJsxv/records/intervals.tsv"
MODES = {
    "widen": "--widen",
    "shapes": "--widen-shapes",
    "conflicts": "--widen-conflicts",
}
LIMITS = {"record": prior.LIMITS["native"], "cold": prior.LIMITS["cold"]}


def inputs(root):
    data = read(Path(__file__).with_name("adapt_intervals.tsv"), HISTORY)
    read(root / BASE, HISTORY)
    specs = list(csv.DictReader(data.decode().splitlines(), delimiter="\t"))
    require([s["case"] for s in specs] == history.CASES, "historical cases")
    require([s["case"] for s in specs if int(s["gap"])] == prior.OPEN, "open roster")
    return specs


def roster(specs, modes):
    return [
        (s, phase, mode)
        for s in specs
        if s["case"] in prior.OPEN
        for phase in LIMITS
        if phase == "record" or s["case"] in prior.COLD
        for mode in modes
    ]


def stage_base(root, binary, out, jobs):
    pin = sha(binary.read_bytes())
    specs = inputs(root)
    out.mkdir(parents=True)
    (out / "logs").mkdir()
    (out / "verify.l3").write_text(history.SCRIPT)
    prev = {}
    with ThreadPoolExecutor(jobs) as pool:
        for batch in pool.map(lambda s: prior.old_pass(root, binary, out, [s]), specs):
            prev.update(batch)
    read(binary, pin)
    archive = {"binary": pin, "history": HISTORY, "owners": prev}
    (out / "base.json").write_bytes(encode(archive))
    table(out / "base.tsv", list(prev.values()))
    print("verified historical owners", len(prev), flush=True)
    return prev


def owner(spec, phase):
    return spec["lower_owner"] if phase == "record" else prior.COLD[spec["case"]][0]


def arguments(spec, phase, mode):
    name = "proof.txt" if phase == "record" else "certify.stdout"
    premise = owner(spec, phase) + "/" + name
    return [
        "joint",
        MODES[mode],
        "source.pb",
        premise,
        "proof.txt",
        *map(str, (*LIMITS[phase], *CAPS)),
    ]


def parse(raw, phase, previous, published):
    label, *fields = raw.decode().split()
    values = dict(field.split("=", 1) for field in fields)
    require(label == "widen" and len(fields) == len(values), "malformed output")
    status = values.pop("status")
    stop = values.pop("stop")
    stats = {k: int(v) for k, v in values.items()}
    require(all(x >= 0 for x in stats.values()), "negative metric")
    require(
        (stats["width"], stats["group_limit"], stats["rounds"]) == LIMITS[phase],
        "limits",
    )
    require(
        stats["work"]
        == sum(stats[k + "_work"] for k in ("intake", "discovery", "replay", "write"))
        <= CAPS[0]
        and stats["peak_bytes"] <= CAPS[1],
        "meter",
    )
    require(stats["published"] == int(published), "publication mismatch")
    if status == "unresolved":
        require(
            not published
            and "lower" not in stats
            and "best_lower" not in stats
            and stop in ("work_limit", "memory_limit", "deadline"),
            "unexpected stop",
        )
        # Carry forward only the earlier verified premise.
        stats["lower"] = previous["lower"]
        stats.setdefault("prior", previous["lower"])
    else:
        require(status == "verified" and stop == "none", "unverified producer")
    require(stats["prior"] == previous["lower"] <= stats["lower"], "prior")
    if "best_lower" in stats:
        require(
            stats["best_lower"] == stats["lower"]
            and bool(published) == (stats["lower"] > stats["prior"]),
            "conflict endpoint",
        )
    if not published:
        require(stats["prior"] == stats["lower"], "unpublished endpoint")
    return {"status": status, "stop": stop, **stats}


def produce(root, binary, out, spec, phase, mode, baseline, pin):
    case = spec["case"]
    tag = f"{phase}/{mode}/{case}"
    folder = out / tag
    folder.mkdir(parents=True)
    old = baseline[owner(spec, phase)]
    cmd = arguments(spec, phase, mode)
    original = read(root / cmd[3], old["proof_sha256"])
    source = read(root / old["owner"] / "source.pb", old["source_file_sha256"])
    (folder / "source.pb").write_bytes(source)
    (folder / "argv.json").write_bytes(encode(cmd))
    (folder / "producer").write_text(pin + "\n")
    with tempfile.TemporaryDirectory() as work:
        premise = Path(work) / "prior.txt"
        premise.write_bytes(original)
        cmd[3] = str(premise)
        result = subprocess.run(
            [binary, *cmd], cwd=folder, capture_output=True, timeout=560, check=False
        )
    (folder / "stdout").write_bytes(result.stdout)
    (folder / "stderr").write_bytes(result.stderr)
    require(result.returncode == 0, (tag, result.returncode, result.stderr))
    stats = parse(result.stdout, phase, old, (folder / "proof.txt").is_file())
    print(
        tag,
        stats["status"],
        stats["lower"],
        "prior",
        stats["prior"],
        "work",
        stats["work"],
        flush=True,
    )


def run(root, binary, out, modes, jobs):
    record = json.loads((out / "base.json").read_text())
    require(record["history"] == HISTORY, "base digest")
    baseline = record["owners"]
    pin = sha(binary.read_bytes())
    tasks = roster(inputs(root), modes)

    # Start heavy cases first. Grade subsequently in deterministic roster order.
    def priority(t):
        spec, phase, mode = t
        return (spec["case"] not in prior.COLD, phase == "cold", mode == "widen")

    def trial(task):
        produce(root, binary, out, *task, baseline, pin)

    with ThreadPoolExecutor(jobs) as pool:
        list(pool.map(trial, sorted(tasks, key=priority)))
    read(binary, pin)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("out", type=Path)
    cli.add_argument("binary", type=Path)
    cli.add_argument("--jobs", type=int, default=1)
    cli.add_argument(
        "--stage", choices=["base", "controls", "conflicts", "all"], default="all"
    )
    args = cli.parse_args()
    base = (args.archive.resolve(), args.binary.resolve(), args.out.resolve())
    if args.stage in ("base", "all"):
        stage_base(*base, args.jobs)
    if args.stage != "base":
        modes = {
            "controls": ["widen", "shapes"],
            "conflicts": ["conflicts"],
            "all": list(MODES),
        }
        run(*base, modes[args.stage], args.jobs)
