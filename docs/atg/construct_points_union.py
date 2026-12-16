"""Reoptimize a joint bank of proposed contacts, projections, and rounded combinations."""

import argparse
import json
from pathlib import Path
from time import monotonic

import construct_points as c
import construct_records_pack as records
import phase_points_residue as residues
from flow_records import require, sha


def run(args, name):
    start = monotonic()
    out = args.out / name
    out.mkdir()
    base, rows, decode = residues.restore(c.ROOT, name)
    inputs = {}

    def read(path):
        content = path.read_bytes()
        inputs[str(path.resolve().relative_to(c.ROOT.resolve()))] = sha(content)
        return content

    for path in (
        folder / name / file for folder in args.banks for file in args.bank_file
    ):
        read(path)
        keys, _ = records.names(path)
        for key in keys:
            require(decode(*c.describe(key)) == key, "bank-key order")
    print(name, "bank", len(rows), monotonic() - start, flush=True)
    for folder in args.points:
        seq = sorted(
            (folder / name).glob("round-*.json"),
            key=lambda p: int(p.stem.split("-")[1]),
        )
        require(seq, "no points history")
        for path in seq:
            for k, j in json.loads(read(path))["delta"]:
                decode(k, j)
    for folder in args.supports:
        for path in sorted((folder / name).glob("round-*.json")):
            for k, j, _, __ in json.loads(read(path))["terms"]:
                decode(k, j)
    (out / "inputs.json").write_bytes(c.pack.encode(inputs))
    print(name, "union", len(rows), monotonic() - start, flush=True)
    best = None
    for i in range(args.rounds + 1):
        z, m, prices = c.pack_lp(rows, base)
        obj = c.charge(rows, base, m)
        print(
            name,
            i,
            len(rows),
            z,
            obj["bonus"],
            float(c.score(obj)),
            obj["endpoint"],
            monotonic() - start,
            flush=True,
        )
        (out / f"round-{i}.json").write_bytes(c.pack.encode(obj))
        if best is None or c.score(obj) > c.score(best):
            best, owner = obj, i
        if i < args.rounds:
            rows.update(c.tableau.reduce(rows, prices, 510901 + i))
            c.pack.flow_bank.cuts(rows, prices, 740100 + i)
    (out / "owner.txt").write_text(f"round-{owner}\n")
    c.publish(args, name, best)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("out", type=Path)
    parser.add_argument(
        "--binary", type=Path, default=c.PRIOR / "final/install/bin/larch3"
    )
    parser.add_argument("--cases", nargs="+", choices=c.CASES, default=c.CASES)
    parser.add_argument("--banks", type=Path, nargs="+", required=True)
    parser.add_argument("--bank-file", nargs="+", default=["bank1"])
    parser.add_argument("--points", type=Path, nargs="*", default=[])
    parser.add_argument("--supports", type=Path, nargs="*", default=[])
    parser.add_argument("--rounds", type=int, default=2)
    args = parser.parse_args()
    args.out.mkdir(parents=True, exist_ok=True)
    (args.out / "logs").mkdir(exist_ok=True)
    for name in args.cases:
        run(args, name)


if __name__ == "__main__":
    main()
