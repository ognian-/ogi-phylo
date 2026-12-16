"""Use the same physical intake and scenario chart for forecasting and slots."""

import argparse
import json
import tempfile
from pathlib import Path
from time import process_time
from unittest.mock import patch

import numpy as np

import adapt_spectrum_ties as ties
import geo_panel as ep
import phase_policy as policy
import phase_temporal as phase
from directed_geometry import check
from next_slots import slot_signal
from phase_temporal_pipeline import cpu, order, price


def capture(root, seed, item):
    literal = ep.charts.literal
    decoded = {}

    def once(data, x):
        if data not in decoded:
            decoded[data] = literal(data, x)
        return decoded[data]

    # One founder per call. Alias by byte identity only on this basis.
    with patch.object(ep.charts, "literal", once):
        value = ep.capture((root, seed, item))
    return value, len(decoded)


def metadata(root, captured, probes):
    item, x, prefix, offers = ep.decode(captured)
    candidates = {r["id"]: r["paths"] for r in item["candidates"]}
    paths = [[str(root / p) for p in candidates[a]] for a in policy.ALL]
    parents = [ties.pool(prefix + offers[a]) for a in policy.ALL]
    cache = {}

    def signal(part, bits, g, parent):
        mask = policy.prefix.observation(parent, part, bits, g)
        key = part, mask
        if key not in cache:
            cache[key] = slot_signal(x, part, [j for j in range(8) if mask & (1 << j)])
        return cache[key]

    positions = [
        [signal(r, b, g, parent) for parent in parents] for r, b, g, _, _ in probes
    ]
    check(
        len(set(cache.values())) == len(cache) and 0 not in cache.values(),
        "slot collision",
    )
    return paths, np.asarray(positions, dtype=np.uint64)


def scenario(captured, probes):
    def law(prefix, bank):
        probes.extend(ties.scenarios(prefix, bank))
        return probes

    return ties.outcomes(captured, law=law)


def run(q, engine, verify):
    source = q.parent / policy.prior.HISTORY
    root = q / "fresh/physical"
    manifest = (root / "test.jsonl").read_bytes()
    seed, n = phase.TEST
    t = process_time()
    costs = policy.prior.history(source)
    history = process_time() - t
    rows = []
    timing = []
    with (
        tempfile.TemporaryDirectory() as tmp,
        patch.object(policy.prefix, "SEED", seed),
        patch.object(policy.prior, "SEED", seed),
    ):
        folder = Path(tmp)
        for i, line in enumerate(manifest.splitlines()):
            case = f"test-{i:03}"
            modes = ["shared", "separate"] if i % 2 == 0 else ["separate", "shared"]
            for mode in modes:
                shared = mode == "shared"
                t0 = process_time()
                item = json.loads(line)
                check(case == item["case"], "menu order")
                if shared:
                    captured, count = capture(root, seed, item)
                else:
                    captured = ep.capture((root, seed, item))
                    count = 2 * len(captured["literals"])
                t1 = process_time()
                probes = []
                weights, codes = (
                    scenario(captured, probes) if shared else ties.outcomes(captured)
                )
                t2 = process_time()
                prices, inverse, indices, batch = order(captured["data"], codes)
                t3 = process_time()
                before = cpu()
                work = price(engine, folder / "batch.txt", prices, indices, batch)
                native = cpu() - before
                t4 = process_time()
                if shared:
                    paths, slots = metadata(root, captured, probes)
                else:
                    meta = policy.prefix.row(root, case, item)
                    paths, slots = meta["paths"], policy.prior.fingerprints(meta)
                t5 = process_time()
                model = policy.model(
                    prices[inverse],
                    np.rint(weights * 120).astype(np.int64),
                    costs,
                    paths,
                    slots,
                )
                (folder / "portfolio.txt").write_bytes(model)
                t6 = process_time()
                timing.append(
                    {
                        "mode": mode,
                        "case": case,
                        "capture": t1 - t0,
                        "chart": t2 - t1,
                        "pack": t3 - t2,
                        "native": native,
                        "dispatch_parse": t4 - t3,
                        "slots": t5 - t4,
                        "model": t6 - t5,
                        "total": t6 - t0 + native,
                    }
                )
                f = q / "policy/depth" / (case + ".model")
                check(model == f.read_bytes(), "different model " + case)
                rows.append(
                    {
                        "mode": mode,
                        "case": case,
                        "decoded": count,
                        "words": len(prices),
                        "binary": len(indices),
                        "native_work": work,
                        "source": ep.sha(batch) if batch else "unresolved",
                        "model": ep.sha(model),
                    }
                )
    check(len(rows) == 2 * n, "cohort coverage")
    files = {"models.tsv": ep.tsv(rows)}
    files["manifest.json"] = ep.encode(
        {
            "engine": ep.sha(engine.read_bytes()),
            "prefix": ep.sha(manifest),
            "previous": ep.sha(source.read_bytes()),
            "source": ep.pins(
                ep.SOURCE,
                [
                    "phase_temporal_shared.py",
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
    totals = {
        mode: {
            k: sum(r[k] for r in timing if r["mode"] == mode)
            for k in timing[0]
            if k not in ("case", "mode")
        }
        for mode in modes
    }
    totals["history"] = history
    print(totals)
    dest = q / "temporal/shared"
    ep.publish(dest, files, verify)
    if not verify:
        ep.publish(
            dest, {"timing.tsv": ep.tsv(timing), "totals.json": ep.encode(totals)}
        )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("engine", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.archive.resolve(), args.engine.resolve(), args.check)
