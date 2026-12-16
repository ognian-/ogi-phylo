"""Price one native depth portfolio per founder using prefix files only."""

import argparse
import json
import subprocess
import tempfile
from pathlib import Path
from time import perf_counter, process_time
from unittest.mock import patch

import numpy as np

import adapt_spectrum_ties as ties
import frontier_trials as ft
import geo_panel as ep
import phase_policy as policy
import phase_temporal as phase
import response_intervene_bits as packed
from directed_geometry import check
from phase_temporal_batch import encode
from phase_temporal_native import cpu


def order(x, codes):
    keys, inverse = np.unique(codes, return_inverse=True)
    prices = packed.predict(x, keys, steps=8)[:, [0, 2, 4, 6, 8]].copy()
    calc = packed.packed(x)
    trees = []
    rows = []
    for i, code in enumerate(keys):
        t = phase.tree.binary(ft.tree(x, *divmod(int(code), 256)), calc)
        if t is not None:
            trees.append(t)
            rows.append(i)
    payload = encode(x, trees) if trees else None
    return prices, inverse.reshape(codes.shape), rows, payload


def price(engine, tmp, prices, rows, payload):
    if payload is None:
        return 0
    tmp.write_bytes(payload)
    lines = (
        subprocess.check_output([engine, "joint", "--forecast", tmp, "--deeper"])
        .decode("ascii")
        .splitlines()
    )

    def parse(line):
        return {k: int(v) for k, v in (s.split("=", 1) for s in line.split()[1:])}

    check(lines[-1].startswith("forecast_stop "), "missing stop")
    for n, (i, line) in enumerate(zip(rows, lines[:-1], strict=True)):
        r = parse(line)
        check(
            line.startswith("forecast_tree ")
            and r["index"] == n
            and r["start"] == prices[i, 2],
            "wrong row",
        )
        prices[i, 3:] = r["sixth"], r["terminal"]
    return parse(lines[-1])["work"]


def run(q, engine, verify, dest):
    root = q / "fresh/physical"
    manifest = (root / "test.jsonl").read_bytes()
    seed, n = phase.TEST
    rows = []
    timing = []
    files = {}
    source = q.parent / policy.prior.HISTORY
    start = process_time()
    costs = policy.prior.history(source)
    history = process_time() - start
    with (
        tempfile.TemporaryDirectory() as tmp,
        patch.object(policy.prefix, "SEED", seed),
        patch.object(policy.prior, "SEED", seed),
    ):
        folder = Path(tmp)
        for i, line in enumerate(manifest.splitlines()):
            t0 = process_time()
            a = perf_counter()
            item = json.loads(line)
            case = f"test-{i:03}"
            check(case == item["case"], "menu order")
            captured = ep.capture((root, seed, item))
            t1 = process_time()
            weights, codes = ties.outcomes(captured)
            t2 = process_time()
            prices, inverse, indices, batch = order(captured["data"], codes)
            t3 = process_time()
            before = cpu()
            work = price(engine, folder / "batch.txt", prices, indices, batch)
            native = cpu() - before
            t4 = process_time()
            meta = policy.prefix.row(root, case, item)
            slots = policy.prior.fingerprints(meta)
            t5 = process_time()
            model = policy.model(
                prices[inverse],
                np.rint(weights * 120).astype(np.int64),
                costs,
                meta["paths"],
                slots,
            )
            (folder / "portfolio.txt").write_bytes(model)
            t6 = process_time()
            timing.append(
                {
                    "case": case,
                    "capture": t1 - t0,
                    "chart": t2 - t1,
                    "pack": t3 - t2,
                    "native": native,
                    "dispatch_parse": t4 - t3,
                    "slots": t5 - t4,
                    "model": t6 - t5,
                    "total": t6 - t0 + native,
                    "wall": perf_counter() - a,
                }
            )
            f = q / "policy/depth" / (case + ".model")
            check(model == f.read_bytes(), "portfolio mismatch: " + case)
            rows.append(
                {
                    "case": case,
                    "words": len(prices),
                    "binary": len(indices),
                    "native_work": work,
                    "source": ep.sha(batch) if batch else "unresolved",
                    "model": ep.sha(model),
                }
            )
    check(len(rows) == n, "cohort count")
    files["models.tsv"] = ep.tsv(rows)
    files["manifest.json"] = ep.encode(
        {
            "engine": ep.sha(engine.read_bytes()),
            "prefix": ep.sha(manifest),
            "previous": ep.sha(source.read_bytes()),
            "source": ep.pins(
                ep.SOURCE,
                [
                    "phase_temporal_pipeline.py",
                    "phase_temporal_batch.py",
                    "phase_temporal_native.py",
                    "phase_policy.py",
                ],
            ),
            "locks": ep.pins(q, ["temporal/freeze.json", "policy/freeze.json"]),
            "files": {"models.tsv": ep.sha(files["models.tsv"])},
        }
    )
    totals = {k: sum(r[k] for r in timing) for k in timing[0] if k != "case"}
    totals["history"] = history
    print(len(rows), sum(r["native_work"] for r in rows), totals)
    ep.publish(q / "temporal" / dest, files, verify)
    if not verify:
        ep.publish(
            q / "temporal" / dest,
            {"timing.tsv": ep.tsv(timing), "totals.json": ep.encode(totals)},
        )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("engine", type=Path)
    cli.add_argument("--dest", default="pipeline")
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.archive.resolve(), args.engine.resolve(), args.check, args.dest)
