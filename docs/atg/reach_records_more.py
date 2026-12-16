"""Refit the 32-site projected genotype trials on d2 and d10."""

import argparse
import json
from pathlib import Path

import numpy as np
import reach_records as rr


def run(q, binary, name, file, out, lib=None, rounds=24):
    spec = rr.inputs(q.parent)[name]
    folder = q.parent / rr.SHIFT / "records" / name
    path = folder / "expanded/bank.txt"
    raw = rr.read(folder / "inputs/prior.txt", spec["lower_proof_sha256"]).decode()
    src = folder / "expanded/source.pb"
    source = rr.read(src, spec["lower_source_file_sha256"])
    codes = rr.columns(*rr.data(src))
    bank = rr.banks.load(path)
    pool = {tuple(row): w for row, w in json.loads(file.read_bytes())}
    rr.require(
        all(w == rr.debit(codes, row) > 0 for row, w in pool.items()),
        "projection debit",
    )
    if lib:
        current = bank
        price = rr.generator(codes, lib)
        seen = {}
        for i in range(rounds):
            value, point, _ = rr.solve(current)
            proposals = dict(price(point, i))
            for key in seen:
                proposals.pop(key, None)
            seen.update(proposals)
            current = rr.extend(current, proposals)
            print(name, i, value, len(proposals), len(seen), flush=True)
        rr.require(list(seen.items()) == list(pool.items()), "changed discovery")
    value, _, weights = rr.solve(rr.extend(bank, pool))
    n = len(bank.rhs)
    selected = {
        row: w
        for (row, w), u in zip(pool.items(), weights[n:], strict=True)
        if u > 1e-10
    }
    print(name, value, "Positive support", len(selected), "of", len(pool), flush=True)
    lines = path.read_text().splitlines()
    header = lines[0].split()
    k = int(header[-1])
    wcount = int(raw.split("weight_rows=")[1].split()[0])
    records = [rr.record(dict.fromkeys(row, 1), w) for row, w in selected.items()]
    keys = [f"P 0 {j} 0" for j in range(wcount, wcount + len(records))]
    header[-2] = str(n - k + len(records))
    wire = "\n".join(
        [
            " ".join(header),
            *lines[1 : n - k + 1],
            *records,
            *lines[n - k + 1 : 2 * n - k + 1],
            *keys,
            *lines[2 * n - k + 1 :],
            "",
        ]
    )
    prior = rr.attach_weights(raw, selected, wcount)
    use = np.r_[weights[: n - k], weights[n:][weights[n:] > 1e-10], weights[n - k : n]]
    dst = out / name
    dst.mkdir(parents=True)
    (out / "logs").mkdir(exist_ok=True)
    filebank = dst / "bank.txt"
    filebank.write_text(wire)
    obj = rr.clipped(filebank, rr.banks.load(filebank), use)
    print(obj["total"], obj["endpoint"], flush=True)
    (dst / "solution.json").write_bytes(rr.encode(obj))
    if obj["endpoint"] <= int(spec["lower"]):
        print("Retain previous receipt", spec["lower"], flush=True)
        return
    proof = rr.native_hybrid.attach(prior, obj).encode()
    (dst / "source.pb").write_bytes(source)
    (dst / "proof.txt").write_bytes(proof)
    result = rr.history.verify(
        out, binary, out, spec, name, rr.sha(source), rr.sha(proof)
    )
    audit = rr.response_proof.audit(dst / "source.pb", dst / "proof.txt")
    rr.require(
        result["lower"] == audit["lower"] == max(obj["endpoint"], int(spec["lower"])),
        "independent replay",
    )
    (dst / "checked.json").write_bytes(rr.encode({"receipt": result, "audit": audit}))
    print(name, obj["total"], obj["endpoint"], rr.sha(proof), flush=True)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("binary", type=Path)
    cli.add_argument("case", choices=["d2", "d10"])
    cli.add_argument("pool", type=Path)
    cli.add_argument("output", type=Path)
    cli.add_argument("--discover", type=Path)
    cli.add_argument("--rounds", type=int, default=24)
    args = cli.parse_args()
    run(
        args.archive.resolve(),
        args.binary.resolve(),
        args.case,
        args.pool,
        args.output.resolve(),
        args.discover,
        args.rounds,
    )
