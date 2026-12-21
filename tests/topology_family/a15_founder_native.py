"""Reproduce the 69 paid TBR scans and run fresh native d10 controls.

python3 -B tests/topology_family/a15_founder_native.py LARCH3 RESULTS_ROOT WORK
The archived binary is used only for the historical TBR donor interface.
"""

import csv
import json
from argparse import ArgumentParser
from hashlib import sha256
from pathlib import Path
from subprocess import run

from a15_founder import Experiment, check, measurements, table
from strassen_founders import SIGNAL_PIN


def digest(path):
    return sha256(path.read_bytes()).hexdigest()


def read(path):
    with path.open() as stream:
        return list(csv.DictReader(stream, delimiter="\t"))


def price(e, path):
    key = digest(path)
    if key not in e.memo:
        value, _, present, _ = measurements(path, e.ranks, e.identity, e.columns)
        e.memo[key] = (key, value, *e.labels(present))
    return e.memo[key]


def tbr(e, exe, first, folder, name, historical=None):
    """Include the terminal no-gain scan and verify each paid step."""
    folder.mkdir(parents=True, exist_ok=True)
    tree = first
    total, ns = 0, 0
    for step in range(24):
        src, before, box, k = price(e, tree)
        witness = folder / f"{step}.pb"
        quote = folder / f"{step}.txt"
        if not quote.exists():
            args = [exe, "joint", "--tbr-donor", tree, witness, "0", "5000000000", "536870912", "30000"]
            result = run(args, capture_output=True, check=True)
            quote.write_bytes(result.stdout)
        info = dict(t.split("=") for t in quote.read_text().split()[1:])
        dst, after, end, j = price(e, witness)
        check(info["status"] == "complete" and info["skipped"] == "0" and after <= before and
              before == int(info["literal"]) == int(info["start"]) and after == int(info["best"]),
              "TBR ledger or score")
        work = int(info["work"])
        total += work
        ns += int(info["elapsed_ns"])
        if historical:
            expected = historical[step]
            fields = (src, dst, work, after, before)
            check(fields == tuple(expected[k] for k in ("input", "witness", "work", "best", "before")),
                  "TBR path differs")
        yield [name, step, src, dst, before, after, box, k, end, j, work, total, ns, info["both"]]
        if before == after:
            check(not historical or len(historical) == step + 1, "TBR early termination")
            return
        tree = witness
    raise RuntimeError("unclosed TBR scan")


def optimize(e, tool, first, folder):
    if not (folder / "RESULT.json").exists():
        cmd = [tool, "optimize", "--source", first, "--out", folder, "--threads", "1",
               "--seed", "799403361", "--refine", "--literal-start", "--founder-arm", "single",
               "--founder-work", "50000000", "--founder-rounds", "6", "--seconds", "60"]
        result = run(cmd, capture_output=True)
        check(result.returncode in (0, 3), result.stderr.decode())
    check(digest(first) == digest(folder / "source.pb"), "changed source")
    return json.loads((folder / "RESULT.json").read_bytes())


def inspect(e, r, name, folder):
    work = 0
    elapsed = 0
    before = price(e, folder / "source.pb")
    after = price(e, folder / "witness.pb")
    verify, path = [], []
    for event in r["founders"]["events"]:
        elapsed += event["wall_ns"]
        work += event["work"] + event["publication_work"] + event["selection_work"]
        check(work == event["work_at"], "work accounting")
        if event["verified"]:
            key, total, box, k = price(e, folder / event["path"])
            check(event["total"] == total, "intermediate repricing")
            verify.append(total)
            path.append([name, event["id"], work, elapsed, key, total, box, k])
    trajectory = r["trajectory"]
    check(work == trajectory["work"] <= 40000000 and trajectory["audit_work"] <= 10000000
          and trajectory["literal_start"] and trajectory["audited"] and min(verify) == after[1]
          and r["upper_bound"] == after[1], "native cost or endpoint")
    return [name, *before, *after, work, trajectory["audit_work"], r["wall_ns"], r["stop"]], path


def main(tool, source, out):
    e = Experiment(source)
    e.memo = {}
    binary = source / "atg-reversals.kWiz1OWq/release/final/bin/larch3"
    folder = source / "atg-horizons.MyeWrJQf/signal"
    raw = (folder / "anchors.json").read_bytes()
    names = [entry["name"] for entry in json.loads(raw)]
    traces = [(folder / "refined" / n / "paid.json").read_bytes() for n in names]
    check(sha256(raw + b"".join(traces)).hexdigest() == SIGNAL_PIN and
          all(step["binary"] == digest(binary) for trace in traces for step in json.loads(trace)),
          "unpinned TBR tool or traces")
    table(out / "tools.tsv", "arm sha256", [("tbr", digest(binary)), ("single", digest(tool))])
    hist = []
    for name, trace in zip(names, traces, strict=True):
        hist.extend(tbr(e, binary, folder / (name + ".pb"), out / "paid" / name, name, json.loads(trace)))
    head = "start step input witness before after box eight end_box end_eight work cumulative ns both"
    table(out / "historical.tsv", head, hist)
    print("historical", len(hist), flush=True)
    paid, direct, paths = [], [], []
    (out / "direct").mkdir(exist_ok=True)
    for row in read(out / "starts.tsv"):
        name = row["start"]
        first = out / "starts" / f"{name}.pb"
        paid.extend(tbr(e, binary, first, out / "paid" / name, name))
        f = out / "direct" / name
        stats, path = inspect(e, optimize(e, tool, first, f), name, f)
        direct.append(stats)
        paths.extend(path)
        if len(direct) % 15 == 0:
            print("native", len(direct), flush=True)
    table(out / "paid.tsv", head, paid)
    table(out / "direct.tsv", "start input before box eight witness after end_box end_eight work audit ns stop",
          direct)
    table(out / "direct-paths.tsv", "start event work ns key score box eight", paths)
    trials = []
    for panel in ("control", "fresh"):
        for row in read(out / panel / "optimize.tsv"):
            f = out / panel / row["case"] / row["seed"] / row["mode"] / "search"
            before = price(e, f / "source.pb")
            after = price(e, f / "witness.pb")
            check(before[0] == row["start_sha256"] and after[0] == row["witness_sha256"] and
                  before[1] == int(row["before"]) and after[1] == int(row["after"]), "A4 lineage")
            trials.append([panel, row["case"], row["seed"], row["mode"], *before, *after,
                           row["work"], row["audit_work"], row["wall_ns"]])
    table(out / "a4.tsv", "panel case seed mode input before box eight witness after end_box end_eight work audit ns",
          trials)
    table(out / "repriced.tsv", "sha256 score box eight", e.memo.values())


if __name__ == "__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("tool", type=Path)
    p.add_argument("source", type=Path)
    p.add_argument("out", type=Path)
    a = p.parse_args()
    main(a.tool, a.source, a.out)
