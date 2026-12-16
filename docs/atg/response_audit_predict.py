"""Combine cached donor words and packed pure-refinement previews."""

import argparse
import json
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path
from time import process_time_ns

import numpy as np
import response_audit_bank as bank
import response_intervene_bits as packed
from diverge_donor import scenarios
from frontier_actions import digest, read, require, table
from geo_panel import capture
from survive_predict import ALL


def outcomes(record, law=scenarios):
    """Same weights and codes as diverge_exact.outcomes for this family."""
    weights = []

    def measured(prefix, bank):
        rows = law(prefix, bank)
        weights.extend(v[-1] for v in rows)
        return rows

    _, words, _ = bank.outcomes(record, measured)
    w = np.asarray(weights)
    require(np.all(w >= 0) and np.isclose(w.sum(), 1), "invalid donor law")
    return w, words


def preview(record, law=scenarios):
    """Latent donor probabilities, arrival words, and five scores per word."""
    weights, codes = outcomes(record, law)
    return weights, codes, packed.predict(record["data"], codes)


def trial(packet):
    src, seed, raw = packet
    record = capture((src, seed, json.loads(raw)))
    t = process_time_ns()
    w, c, s = preview(record)
    elapsed = process_time_ns() - t
    return record["row"]["case"], elapsed, w, c, s


def compare(q, workers, check):
    source = q / "fresh/physical"
    manifest = source / "test.jsonl"
    archive = q / "intervene/preview.npz"
    lock = read(q / "intervene/freeze.json")
    require(
        digest(archive) == lock["files"][archive.name]
        and lock["actions"] == ALL
        and digest(manifest) == lock["menu"]["fresh/physical/test.jsonl"],
        "preview pin",
    )
    with ProcessPoolExecutor(workers) as pool:
        rows = list(
            pool.map(
                trial,
                ((source, lock["seed"], s) for s in manifest.read_bytes().splitlines()),
            )
        )
    with np.load(archive) as original:
        for i, k in enumerate(("weights", "codes", "scores"), 2):
            generated = np.stack([r[i] for r in rows])
            require(np.array_equal(original[k], generated), k)
            print(k, generated.shape, generated.size)
    path = q / "audit/preview.tsv"
    if not check:
        table(path, [{"case": c, "cpu_ns": elapsed} for c, elapsed, *_ in rows])
    print("Combined simulation CPU seconds", sum(r[1] for r in rows) / 1e9)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--workers", type=int, default=2)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    compare(args.archive.resolve(), args.workers, args.check)
