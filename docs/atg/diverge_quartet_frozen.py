"""E4 frozen G4 projection test, separate from the 200 finite synthetic cases."""

import argparse
import csv
import json
import tempfile
from concurrent.futures import ProcessPoolExecutor
from functools import cache
from pathlib import Path

import diverge_quartet as study
import flow_shape_check as independent
import numpy as np
from flow_shape_check import DATA, require

TIPS = 7
BUDGET = (5_000_000_000, *study.LIMITS[1:])


def projection(folder, record):
    lines = (folder / "proof.txt").read_text().splitlines()
    source = folder / "source.pb"
    require(
        lines[0] == "LARCH3-G4-1 shape"
        and lines[1] == record["file_sha256"] == study.sha(source)
    )
    require(lines[2] == record["named_basis"])
    g = independent.native(source)
    obs = independent.parse_tree(g)[0]
    independent.check_identity(
        {"observations_sha256": lines[2], "reference_sha256": lines[3]},
        obs,
        g.reference,
        g.reference_id,
    )
    names = sorted(obs)
    reference = [1 << b"ACGT".index(x) for x in g.reference.upper()]
    states = [0, *reference]
    for observation in obs.values():
        for pos, mask in observation:
            states[pos] |= mask
    floors = [max(x.bit_count() - 1, 0) for x in states]
    singleton = sum(floors)
    require(singleton == int(record["singleton"]) == int(lines[5].split()[0]))
    blocks = []
    for line in lines[6:]:
        width, *r = map(int, line.split())
        require(1 <= width <= 3 and len(r) == 6 and not any(r[width:3]))
        blocks.append(r[:width])
    k = len(blocks)
    sites = [p for b in blocks for p in b]
    require(
        len(sites) == len(set(sites))
        and 1 <= min(sites) <= max(sites) <= len(reference)
    )
    require(k == int(record["blocks"]) == int(lines[4].split()[3]))
    fixed = [reference[p - 1] for p in sites]
    profiles = [dict(obs[name]) for name in names[:TIPS]]
    patterns = [
        (m, *(profile.get(p, m) for profile in profiles))
        for p, m in zip(sites, fixed, strict=True)
    ]
    unique, ids = np.unique(np.array(patterns), axis=0, return_inverse=True)
    alphabet = [1, 2, 4, 8]
    calls = np.array([[alphabet.index(x) for x in v] for v in unique]).T
    # Keep batches small even when each paid site has a different pattern.
    scored = np.column_stack(
        [
            independent.sankoff(calls[1:, j : j + 8], calls[0, j : j + 8])
            for j in range(0, calls.shape[1], 8)
        ]
    )
    columns = scored[:, ids.ravel()]
    starts = np.cumsum([0, *map(len, blocks[:-1])])
    full = np.add.reduceat([floors[p] for p in sites], starts)
    # Paid block on a full tree costs at least its singleton sum on all
    # observations and at least its cost on the restricted seven-tip tree.
    excess = np.maximum(0, np.add.reduceat(columns, starts, axis=1) - full)
    sharp = singleton + int(excess.sum(axis=1).min())
    base = singleton + int(excess.min(axis=0).sum())
    excess -= excess.min(axis=0)

    @cache
    def prices(q, atoms):
        order, starts, _ = independent.axis(TIPS, q)
        costs = excess[:, atoms].sum(axis=1)
        return np.minimum.reduceat(costs[order], starts).tolist()

    meta = {
        "source": lines[1],
        "receipt": study.sha(folder / "proof.txt"),
        "optimum": sharp,
    }
    return meta, (TIPS, k, base, prices), len(names), len(set(patterns))


def experiment(item):
    binary, r = item
    study.LIMITS = BUDGET
    label = r["case"]
    folder = DATA / "frozen" / label
    with tempfile.TemporaryDirectory() as tmp:
        path = Path(tmp) / "mixed.txt"
        status = study.native(binary, folder, path, TIPS, "mixed")
        blob = path.read_bytes()
        audit = study.native(binary, folder, path, TIPS)
        require(blob == path.read_bytes())
        meta, args, tips, patterns = projection(folder, r)
        quote = study.numeric(blob, meta, "mixed", args)
        for key in ("denominator", "payments", "messages", "quartet"):
            require(status[key] == audit[key] == quote[key])
        require(status["prior"] == audit["prior"] == int(r["shape"]))
        require(
            status["lower"] == audit["lower"] == max(status["prior"], status["quartet"])
        )
        require(status["candidate_bytes"] == audit["candidate_bytes"] == len(blob))
        return {
            "case": label,
            "names": tips,
            "tips": TIPS,
            "patterns": patterns,
            "blocks": args[1],
            "singleton": int(r["singleton"]),
            "base": args[2],
            **quote,
            "projection": meta["optimum"],
            "g4": status["prior"],
            "combined": status["lower"],
            "archived": int(r["archived_lower"]),
            "work": status["work"],
            "verify_work": audit["work"],
            "peak_bytes": status["peak_bytes"],
            "verify_peak": audit["peak_bytes"],
            "source": meta["source"],
            "g4_digest": meta["receipt"],
            "recipe": study.sha(path),
        }, blob


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("out", type=Path)
    parser.add_argument("--binary", required=True, type=Path)
    parser.add_argument("--verify", action="store_true")
    parser.add_argument("--jobs", choices=(1, 2, 3), type=int, default=2)
    args = parser.parse_args()
    binary = args.binary.resolve()
    fingerprint = study.sha(binary)
    with (DATA / "frozen.tsv").open() as f:
        records = list(csv.DictReader(f, delimiter="\t"))
    require(
        [r["case"] for r in records] == [*(f"d{i}" for i in range(1, 11)), "Startmat"]
    )
    table = []
    files = {}
    with ProcessPoolExecutor(args.jobs) as pool:
        for row, blob in pool.map(experiment, ((binary, r) for r in records)):
            table.append(row)
            files[row["case"] + ".txt"] = blob
            print(
                *(
                    row[k]
                    for k in (
                        "case",
                        "singleton",
                        "base",
                        "quartet",
                        "projection",
                        "g4",
                        "archived",
                    )
                ),
                flush=True,
            )
    require(study.sha(binary) == fingerprint)
    files["results.tsv"] = study.tsv(table)
    manifest = {
        "binary": fingerprint,
        "limits": BUDGET,
        "tips": TIPS,
        "mode": "mixed",
        "source": {
            p.name: study.sha(p)
            for p in (
                Path(__file__),
                Path(study.__file__),
                Path(independent.__file__),
                study.ROOT / "tests/topology_certify/replay.py",
            )
        },
        "table": study.sha(DATA / "frozen.tsv"),
        "files": {k: study.hashlib.sha256(v).hexdigest() for k, v in files.items()},
    }
    files["manifest.json"] = (
        json.dumps(manifest, sort_keys=True, indent=2) + "\n"
    ).encode()
    for path, blob in files.items():
        study.write(args.out / path, blob, args.verify)


if __name__ == "__main__":
    main()
