"""Measure donor acquisition and a capped second reopen in native Larch3.

python3 -B tests/topology_family/a16_accept_panels.py LARCH3 RESULTS_ROOT FRESH_FOUNDERS NEW_WORK_DIR
"""

from argparse import ArgumentParser
import json
from pathlib import Path
import subprocess

from a15_founder import check, table
from a15_founder_native import digest, read
from a16_accept_grammar import A15


def panels(source, fresh):
    folder = source / A15 / "founder"
    rows = read(folder / "starts.tsv")
    check(digest(folder / "starts.tsv") == "72e094b17c3b94d5bc55ec62544befbaba1bd993a6a395ac484b3ec8af775e60",
          "A15 start pool changed")
    starts = {r["start"]: folder / "starts" / (r["start"] + ".pb") for r in rows}
    pairs = [r for r in rows if r["radius"] == "anchor" and r["lineage"] in ("52-menu", "57-menu")]
    check(len(starts) == 105 and len(pairs) == 2, "wrong panel")
    yield "second-4096", list(starts.values()), 4096
    yield "pair", [starts[r["start"]] for r in pairs], 0
    yield "other-five", [starts[r["start"]] for r in rows if r["radius"] == "anchor" and r not in pairs], 0
    contact = read(source / A15 / "temporal/temporal-contact.tsv")
    away = [r for r in contact if r["end_parent"] == "1" and int(r["end_bits"]) & 6 == 0 and r["after"] == "629"]
    check(len(away) == 14, "wrong alternative witnesses")
    paths = [folder / "direct" / r["start"] / "witness.pb" for r in away]
    yield "new-right", paths, 0
    yield "augmented", list(starts.values()) + paths, 0
    if fresh:
        records = read(fresh / "starts.tsv")
        for group, n in (("de-novo", 6), ("natural", 6), ("warm", 2), ("cold", 2), ("all", 16)):
            files = [fresh / "starts" / (r["start"] + ".pb") for r in records
                     if r["radius"] == "anchor" and (group == "all" or r["lineage"].endswith("-" + group))]
            check(len(files) == n, "fresh donor acquisition")
            yield "fresh-" + group, files, 0


def main(binary, source, fresh, work):
    work.mkdir()
    ledger, costs = [], []
    for case, files, second in panels(source, fresh):
        listing = work / (case + ".list")
        listing.write_text("".join(str(path.resolve(strict=True)) + "\n" for path in files))
        out = work / case
        flags = ["--source", files[0], "--founders", listing, "--seconds", "300", "--work", "100000000000",
                 "--memory-mib", "2048"]
        if second:
            flags.extend(("--second", str(second)))
        for command, option in (("symbolic-topologies", "--out"), ("verify-symbolic", "--result")):
            run = subprocess.run([binary, command, option, out, *flags], capture_output=True, timeout=330)
            (work / f"{case}-{command}.json").write_bytes(run.stdout)
            check(run.returncode == 0, (case, command, run.stderr[-512:], run.stdout[-512:]))
            meter = json.loads(run.stdout)
            costs.append([case, command, meter["work"], meter["peak_bytes"], meter["elapsed_ns"]])
        info = json.loads((out / "RESULT.json").read_bytes())
        check(info["complete"] and not info["global_coverage"] and info["founders"] == len(files)
              and info["second"] == second, "bad expansion result")
        inputs = read(out / "founder-inputs.tsv")
        for i, (path, row) in enumerate(zip(files, inputs, strict=True), 1):
            check(row["sha256"] == digest(path) and int(row["founder"]) == i and int(row["nni"]) == 590,
                  "changed founder or missing proposals")
        floor = min(int(r["score"]) for r in inputs)
        for r in read(out / "expansion.tsv"):
            ledger.append([case, len(files), len(set(row["sha256"] for row in inputs)), floor, *r.values()])
        table(work / "panels.tsv", "case inputs hashes floor " + " ".join(r.keys()), ledger)
        table(work / "budget.tsv", "case operation work peak_bytes elapsed_ns", costs)
        print(case, info["score"], info["named_count"], flush=True)


if __name__ == "__main__":
    p = ArgumentParser(description=__doc__)
    for key in ("binary", "source", "fresh", "work"):
        p.add_argument(key, type=Path)
    args = p.parse_args()
    main(args.binary, args.source, args.fresh, args.work)
