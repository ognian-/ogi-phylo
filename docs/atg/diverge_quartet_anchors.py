"""E4 replay of the fixed G4-anchored rank list on eleven historical sources."""

import argparse
import csv
import hashlib
import json
import tempfile
from concurrent.futures import ProcessPoolExecutor
from functools import cache
from pathlib import Path

import diverge_quartet as study
import diverge_quartet_frozen as frozen
import diverge_quartet_names as selection
import flow_shape_check as independent
import numpy as np
from flow_shape_check import DATA, require


def pricing(folder, record, pick):
    """Recover the exact seven ordered tips and every global singleton floor."""
    n = frozen.TIPS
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
    reference = g.reference.upper()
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
    offsets = {p: i for i, p in enumerate(sites)}
    full = np.array([0, *[1 << b"ACGT".index(x) for x in reference]], dtype=np.uint8)
    ref = full[sites]
    data = np.tile(ref, (len(names), 1))
    for t, name in enumerate(names):
        for p, m in obs[name]:
            full[p] |= m
            if p in offsets:
                data[t, offsets[p]] = m
    floors = [max(0, int(v).bit_count() - 1) for v in full]
    singleton = sum(floors)
    require(singleton == int(record["singleton"]) == int(lines[5].split()[0]))
    anchors = list(map(int, lines[4].split()[:3]))
    selected = selection.choose(data, ref, anchors)
    require(n == len(set(selected)) and pick["ranks"] == ",".join(map(str, selected)))
    patterns, ids = np.unique(
        np.vstack((ref, data[selected])).T, axis=0, return_inverse=True
    )
    alphabet = [1, 2, 4, 8]
    calls = np.array([[alphabet.index(x) for x in v] for v in patterns]).T
    scored = np.column_stack(
        [
            independent.sankoff(calls[1:, j : j + 8], calls[0, j : j + 8])
            for j in range(0, calls.shape[1], 8)
        ]
    )
    columns = scored[:, ids.ravel()]
    starts = np.cumsum([0, *map(len, blocks[:-1])])
    thresholds = np.add.reduceat([floors[p] for p in sites], starts)
    excess = np.maximum(0, np.add.reduceat(columns, starts, axis=1) - thresholds)
    sharp = singleton + int(excess.sum(axis=1).min())
    base = singleton + int(excess.min(axis=0).sum())
    require(base == int(pick["base"]) and sharp == int(pick["projection"]))
    excess -= excess.min(axis=0)

    @cache
    def prices(q, atoms):
        order, starts, _ = independent.axis(n, q)
        costs = excess[:, atoms].sum(axis=1)
        return np.minimum.reduceat(costs[order], starts).tolist()

    meta = {
        "source": lines[1],
        "receipt": study.sha(folder / "proof.txt"),
        "optimum": sharp,
    }
    return meta, (n, k, base, prices)


def experiment(item):
    binary, r, pick, first = item
    study.LIMITS = frozen.BUDGET
    label = r["case"]
    require(label == pick["case"] == first["case"] and pick["mode"] == "anchored")
    folder = DATA / "frozen" / label
    ranks = pick["ranks"]
    with tempfile.TemporaryDirectory() as tmp:
        path = Path(tmp) / "mixed.txt"
        status = study.native(binary, folder, path, ranks, "mixed")
        blob = path.read_bytes()
        audit = study.native(binary, folder, path, ranks)
        require(blob == path.read_bytes())
        meta, args = pricing(folder, r, pick)
        require(
            meta["source"] == first["source"] and meta["receipt"] == first["g4_digest"]
        )
        header = (
            study.MAGIC
            + " ranks\n"
            + meta["source"]
            + "\n"
            + meta["receipt"]
            + "\n"
            + ranks.replace(",", " ")
            + "\n"
        ).encode()
        require(blob.startswith(header), "rank header")
        regular = (
            study.MAGIC + "\n" + meta["source"] + "\n" + meta["receipt"] + "\n"
        ).encode() + blob[len(header) :]
        quote = study.numeric(regular, meta, "mixed", args)
        for key in ("denominator", "payments", "messages", "quartet"):
            require(status[key] == audit[key] == quote[key])
        require(status["prior"] == audit["prior"] == int(r["shape"]))
        require(
            status["lower"] == audit["lower"] == max(status["prior"], status["quartet"])
        )
        require(status["candidate_bytes"] == audit["candidate_bytes"] == len(blob))
        require(status["tips"] == audit["tips"] == args[0])
        return {
            "case": label,
            "ranks": ranks,
            "base": args[2],
            **quote,
            "projection": meta["optimum"],
            "prefix": first["quartet"],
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


def read(path):
    with path.open() as f:
        return list(csv.DictReader(f, delimiter="\t"))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path)
    parser.add_argument("--binary", required=True, type=Path)
    parser.add_argument("--verify", action="store_true")
    parser.add_argument("--jobs", choices=(1, 2, 3), type=int, default=2)
    args = parser.parse_args()
    binary = args.binary.resolve()
    fingerprint = study.sha(binary)
    inputs = (
        DATA / "frozen.tsv",
        args.folder / "names.tsv",
        args.folder / "results.tsv",
    )
    records, all_names, first = map(read, inputs)
    names = [r for r in all_names if r["mode"] == "anchored"]
    require(
        [r["case"] for r in records] == [*(f"d{i}" for i in range(1, 11)), "Startmat"]
    )
    table = []
    files = {}
    with ProcessPoolExecutor(args.jobs) as pool:
        for row, blob in pool.map(
            experiment, ((binary, *r) for r in zip(records, names, first, strict=True))
        ):
            table.append(row)
            files[row["case"] + ".txt"] = blob
            print(
                *(
                    row[k]
                    for k in (
                        "case",
                        "prefix",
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
        "limits": frozen.BUDGET,
        "tips": frozen.TIPS,
        "mode": "mixed",
        "source": {
            p.name: study.sha(p)
            for p in (
                Path(__file__),
                Path(study.__file__),
                Path(frozen.__file__),
                Path(selection.__file__),
                Path(independent.__file__),
                study.ROOT / "tests/topology_certify/replay.py",
            )
        },
        "inputs": {p.name: study.sha(p) for p in inputs},
        "files": {k: hashlib.sha256(v).hexdigest() for k, v in files.items()},
    }
    files["manifest.json"] = (
        json.dumps(manifest, sort_keys=True, indent=2) + "\n"
    ).encode()
    for path, blob in files.items():
        study.write(args.folder / "anchored" / path, blob, args.verify)


if __name__ == "__main__":
    main()
