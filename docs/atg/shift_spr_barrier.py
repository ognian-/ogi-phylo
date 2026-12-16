"""Audit additional SPR searches through temporarily higher-priced neighbors."""

import argparse
import subprocess
from collections import Counter
from pathlib import Path

from construct_windows import encode
from directed_oracle import native
from frontier_actions import digest, require, table
from shift_spr import (
    HISTORY,
    MOVE_FIELDS,
    apply_move,
    compile_driver,
    physical,
    prepare,
    rows,
    uncompressed,
)
from survive_predict import read_rows

PILOTS = (
    ("d2", "uphill", 450),
    ("d3", "uphill", 6),
    ("d4", "uphill", 6),
    ("d8", "uphill", 10000),
    ("d8", "full", 10000),
)


def fingerprint(graph, n):
    def visit(i, parent):
        return i if i < n else frozenset(visit(j, i) for j in graph[i] if j != parent)

    return visit(graph[0][0], 0)


def inspect(q, case, kind, cap, baseline, check, rerun):
    dest = q / "spr"
    folder = dest / case
    src = q.parent / HISTORY / "natural" / case / "run/witness.pb"
    data, graph, names = prepare(src)
    require(
        digest(folder / "input.txt") == baseline["input_sha"]
        and data == (folder / "input.txt").read_bytes(),
        "basis",
    )
    log = folder / f"{kind}.txt"
    if rerun or not log.exists():
        require(not check or log.exists(), "missing barrier")
        call = subprocess.check_output([dest / "scan", str(cap), kind], input=data)
        if log.exists():

            def objective(raw):
                return [
                    line for line in raw.splitlines() if not line.startswith(b"cost ")
                ]

            require(objective(call) == objective(log.read_bytes()), "barrier changed")
        else:
            log.write_bytes(call)
    lines = log.read_bytes().splitlines()
    count = int(baseline["neighbors"])
    bands = [count]
    if kind == "uphill":
        tag, *values = lines.pop(1).split()
        bands = list(map(int, values))
        require(tag == b"bands" and len(bands) == 3, "bands")
    samples = list(rows(case, b"\n".join(lines)))
    require(len(samples) == 1 + sum(min(cap, n) for n in bands), "missing second scans")
    source = native(src)
    expected, base, _, full = encode(source)
    raw = [base[i] for i in sorted(base)]
    start, parity = uncompressed(graph, raw, full)
    require(start == expected == int(baseline["start"]), "initial")
    seen = set()
    unique = set()
    prices = Counter()
    for r in samples:
        require(r["cases"] == count, "partial neighborhood")
        if not r["scan"]:
            continue
        key = tuple(r[k] for k in MOVE_FIELDS[:4])
        require(key not in seen, "duplicate seed")
        seen.add(key)
        changed = apply_move(graph, r)
        price, bits = uncompressed(changed, raw, full)
        require(
            price == r["score"] == r["start"]
            and (bits ^ parity).bit_count() == r["flips"],
            "wrong first price",
        )
        require(r["best_score"] <= expected, "inverse SPR failed")
        if kind == "full":
            identity = fingerprint(changed, len(raw))
            require(identity not in unique, "duplicate first topology")
            unique.add(identity)
        prices[price - expected] += 1
        if r["best_score"] < expected:
            winner = apply_move(changed, {k: r["best_" + k] for k in MOVE_FIELDS})
            target = r["best_score"]
            require(uncompressed(winner, raw, full)[0] == target, "false win")
            r["winner_pb"] = physical(
                folder / f"{kind}-win-{r['scan']}.pb",
                source,
                winner,
                names,
                target,
                check,
            )
    if kind == "uphill":
        require(
            prices == Counter({i + 1: min(b, cap) for i, b in enumerate(bands)}),
            "wrong band",
        )
    return {
        "case": case,
        "mode": kind,
        "start": expected,
        "best": min(r["best_score"] for r in samples),
        "eligible": sum(bands),
        "seeds": len(samples) - 1,
        "max_uphill": max(prices),
        "paths": count * (len(samples) - 1),
        "work": sum(r["work"] for r in samples),
        "cpu_us": samples[-1]["cumulative_us"],
        "peak_kib": samples[-1]["peak_kib"],
        "log": digest(log),
    }


def run(q, check, rerun):
    dest = q / "spr"
    compile_driver(dest / "scan")
    basis = {r["case"]: r for r in read_rows(dest / "results.tsv")}
    out = []
    for case, kind, cap in PILOTS:
        row = inspect(q, case, kind, cap, basis[case], check, rerun)
        print(row, flush=True)
        out.append(row)
    file = dest / "barrier.tsv"
    table(file, out, check=check or file.exists())


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    cli.add_argument("--rerun", action="store_true")
    args = cli.parse_args()
    run(args.archive.resolve(), args.check, args.rerun)
