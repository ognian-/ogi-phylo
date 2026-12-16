"""Generate paired counterexample and ordinary conflict widening trials."""

import argparse
import csv
import json
import subprocess
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

import next_records as old
from next_records import encode, history, prior, read, require, sha, table

HISTORY = "1b6c984926f1f77621a1b2eb6b5e683f091518a7f8622158193623c9662b1eb4"
ARCHIVE = "atg-native-adapt.VO62Qkr5/records/grade"
CONTROL = "conflicts"
DIRECTED = "counter"
MODES = [CONTROL, DIRECTED]


def inputs(root):
    data = read(Path(__file__).with_name("next_records_intervals.tsv"), HISTORY)
    read(root / ARCHIVE / "intervals.tsv", HISTORY)
    specs = list(csv.DictReader(data.decode().splitlines(), delimiter="\t"))
    require([s["case"] for s in specs] == history.CASES, "roster")
    require([s["case"] for s in specs if int(s["gap"])] == prior.OPEN, "open set")
    return specs


def baseline(root, binary, out, jobs):
    pin = sha(binary.read_bytes())
    specs = inputs(root)
    (out / "logs").mkdir(parents=True)
    (out / "verify.l3").write_text(history.SCRIPT)

    def reopen(s):
        return prior.old_pass(root, binary, out, [s])

    records = {}
    with ThreadPoolExecutor(jobs) as pool:
        for batch in pool.map(reopen, specs):
            records.update(batch)
    read(binary, pin)
    data = {"binary": pin, "history": HISTORY, "owners": records}
    (out / "base.json").write_bytes(encode(data))
    table(out / "base.tsv", list(records.values()))
    print("verified historical owners", len(records), flush=True)
    return records


def tasks(root, modes):
    cases = old.roster(inputs(root), modes)
    return sorted(cases, key=lambda t: (t[0]["case"] not in prior.COLD, t[1] == "cold"))


def controls(root, binary, out, jobs):
    pin = sha(binary.read_bytes())
    records = baseline(root, binary, out, jobs)

    def dispatch(t):
        old.produce(root, binary, out, *t, records, pin)

    with ThreadPoolExecutor(jobs) as pool:
        list(pool.map(dispatch, tasks(root, [CONTROL])))
    read(binary, pin)


POINTS = "f8ccbd09af7bd54a5eeb40558ba502d4acf4c9efabaab1bee0512b13bdbd7d5e"
SHUFFLED = "shuffled"
RESTORED = "restored"
RESTORED_POINTS = "ad52f6cf260132d9c2e0fa226086982af9c32dcc26ea1756e63bf0761bc7726d"


def point_file(out, name, mode):
    restored = mode == RESTORED
    directory = out / (RESTORED if restored else "points")
    metadata = read(directory / "inputs.tsv", RESTORED_POINTS if restored else POINTS)
    (entry,) = [
        r
        for r in csv.DictReader(metadata.decode().splitlines(), delimiter="\t")
        if r["case"] == name
    ]
    key = "training" if mode == DIRECTED else mode
    filename = name if mode in (DIRECTED, RESTORED) else mode + "-" + name
    return read(directory / (filename + ".txt"), entry[key])


def arguments(spec, phase):
    cmd = old.arguments(spec, phase, CONTROL)
    cmd[1] = "--widen-counter"
    return [*cmd, "--points", "points.txt"]


def trial(root, out, binary, pin, spec, phase, mode, records):
    case = spec["case"]
    tag = f"{phase}/{mode}/{case}"
    folder = out / tag
    folder.mkdir(parents=True)
    cmd = arguments(spec, phase)
    previous = records[old.owner(spec, phase)]
    original = read(root / cmd[3], previous["proof_sha256"])
    source = read(
        root / previous["owner"] / "source.pb", previous["source_file_sha256"]
    )
    (folder / "source.pb").write_bytes(source)
    (folder / "points.txt").write_bytes(point_file(out, case, mode))
    (folder / "argv.json").write_bytes(encode(cmd))
    (folder / "producer").write_text(pin + "\n")
    with tempfile.TemporaryDirectory() as work:
        premise = Path(work) / "previous.txt"
        premise.write_bytes(original)
        cmd[3] = str(premise)
        result = subprocess.run(
            [binary, *cmd], cwd=folder, capture_output=True, timeout=560, check=False
        )
    (folder / "stdout").write_bytes(result.stdout)
    (folder / "stderr").write_bytes(result.stderr)
    require(result.returncode == 0, (tag, result.returncode, result.stderr))
    stats = old.parse(result.stdout, phase, previous, (folder / "proof.txt").is_file())
    print(
        tag,
        stats["status"],
        stats["lower"],
        "prior",
        stats["prior"],
        "work",
        stats["work"],
        "coverage",
        stats["point_covered"],
        flush=True,
    )


def comparison(root):
    primary = tasks(root, [DIRECTED])
    return primary + [(s, p, SHUFFLED) for s, p, _ in primary if p == "cold"]


def restored_cases(root):
    return [
        (s, phase, RESTORED)
        for s, phase, _ in tasks(root, [DIRECTED])
        if s["case"] in prior.COLD and phase == "record"
    ]


def directed(root, binary, out, jobs, restored=False):
    pin = sha(binary.read_bytes())
    base = json.loads((out / "base.json").read_text())
    require(base["history"] == HISTORY, "input history")

    def dispatch(t):
        trial(root, out, binary, pin, *t, base["owners"])

    with ThreadPoolExecutor(jobs) as pool:
        list(pool.map(dispatch, restored_cases(root) if restored else comparison(root)))
    read(binary, pin)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("study", type=Path)
    cli.add_argument("binary", type=Path)
    cli.add_argument(
        "--stage", choices=["controls", "directed", RESTORED], required=True
    )
    cli.add_argument("--jobs", type=int, default=1)
    args = cli.parse_args()
    run = args.archive.resolve(), args.binary.resolve(), args.study.resolve(), args.jobs
    if args.stage == "controls":
        controls(*run)
    else:
        directed(*run, restored=args.stage == RESTORED)
