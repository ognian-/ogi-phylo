"""Refit each finite packing and save independently checkable coverage witnesses."""

import argparse
import json
from concurrent.futures import ProcessPoolExecutor
from fractions import Fraction as Q
from pathlib import Path
from time import monotonic

import construct_counter_ceiling as prices
import construct_records_bank as banks
import construct_records_pack as refit
import shift_records as s
import shift_records_run as run


def folder(path, mode):
    return path / ("expanded" if mode == "cells" else mode)


def certify(study, binary, spec, mode):
    root, name = study.parent.parent, spec["case"]
    path = folder(study / name, mode) / "bank.txt"
    out = study / name / "refit"
    (out / "logs").mkdir(parents=True, exist_ok=True)
    (out / "verify.l3").write_text(s.history.SCRIPT)
    previous = out / mode / "run.json"
    if not previous.exists():
        refit.pack(root, binary, spec, path, out, mode, 45)
    report = json.loads(previous.read_bytes())
    if report["status"] == 1:
        s.require(report["bank"] == s.sha(path.read_bytes()), "changed LP input")
        previous.parent.rename(out / (mode + "-timeout"))
        report = refit.pack(root, binary, spec, path, out, mode, 180)
    s.require(not report["status"], "LP unresolved")
    bank = banks.load(path)
    rational = Q(report["total"])
    start = monotonic()
    best = None
    for method in (
        ["highs-ipm", "highs-ds"] if name == "d3" else ["highs-ds", "highs-ipm"]
    ):
        d, v = prices.primal(bank, method)
        upper = prices.validate(bank, d, v)
        s.require(upper >= rational, "rationality")
        if best is None or upper < Q(best["upper"]):
            best = {"method": method, "d": d, "values": v, "upper": str(upper)}
        if upper == rational:
            break
    best["price_seconds"] = monotonic() - start
    if mode in ("cells", "combined"):
        start = monotonic()
        target = int(spec["lower"])
        point, status = banks.feasibility(bank, banks.groups(bank), target, seconds=8)
        best["integer_status"] = status
        best["integer_seconds"] = monotonic() - start
        if point is not None:
            s.require(bank.verify(point[None, :])[0] == target, "integer target")
            (out / mode / "point.txt").write_bytes(banks.wire(point[None, :]))
    (out / mode / "cover.json").write_bytes(s.encode(best))
    print(
        "COVER",
        name,
        mode,
        rational,
        best["upper"],
        best.get("integer_status"),
        flush=True,
    )


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("study", type=Path)
    cli.add_argument("binary", type=Path)
    cli.add_argument("--jobs", type=int, default=1)
    cli.add_argument("--cases", nargs="+", default=s.TRIALS)
    cli.add_argument("--modes", nargs="+", default=run.MODES)
    args = cli.parse_args()
    study = args.study.resolve()
    specs = {r["case"]: r for r in s.inputs(study.parent.parent)}
    with ProcessPoolExecutor(args.jobs) as pool:
        futures = [
            pool.submit(certify, study, args.binary.resolve(), specs[name], mode)
            for mode in args.modes
            for name in args.cases
        ]
        for f in futures:
            f.result()


if __name__ == "__main__":
    main()
