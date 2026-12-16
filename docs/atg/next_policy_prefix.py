"""Price slot observations of hypothetical donors from the allowed prefix."""

import argparse
import json
from hashlib import sha256
from pathlib import Path
from time import process_time_ns

from diverge_donor import scenarios
from frontier_actions import digest, read, require, write
from frontier_trials import data
from geo_hull import Messages
from next_fresh import CASES, SEED
from realize_geometry import literal, pool, rights
from survive_predict import ALL


def key(part, bits, genome):
    return sha256(bytes([part, bits]) + genome).hexdigest()


def observation(parents, part, bits, genome):
    old = parents.get((part, genome), 0)
    added = rights(bits) & ~old
    slots = sum(1 << i for i in range(8) if added & (3 << (2 * i)))
    return slots


def row(root, case, item):
    require(item["case"] == case, "wrong case")
    x = data(f"literal-{SEED}/{case}")

    def path(name):
        return f"inputs/{case}/{name}.pb"

    def decode(name):
        return literal((root / name).read_bytes(), x)

    require(item["prefix"] == [path(i) for i in range(4)], "unexpected prefix")
    prefix = list(map(decode, item["prefix"]))
    slate = {c["id"]: c for c in item["candidates"]}
    require(len(slate) == len(item["candidates"]) == len(ALL), "menu")
    parents = []
    paths = []
    quote = []
    for a in ALL:
        c = slate[a]
        count = 0 if a == "hold" else 2 if c["pack"] in ("cross", "split") else 1
        require(
            c["paths"] == [path(f"{a}-{j}") for j in range(count)], "unexpected action"
        )
        parents.append(pool(prefix + list(map(decode, c["paths"]))))
        paths.append([str(root / s) for s in c["paths"]])
        quote.append(c["physical"]["after"])
    rows = []
    for r, b, g, _, w in scenarios(prefix, Messages(x)):
        rows.append(
            {
                "key": key(r, b, g),
                "part": r,
                "slots": [observation(m, r, b, g) for m in parents],
                "mass": round(120 * w),
            }
        )
    require(len(rows) == 50 and sum(r["mass"] for r in rows) == 120, "wrong law")
    return {"case": case, "rows": rows, "paths": paths, "quote": quote}


def build(q, check):
    root = q / "fresh/physical"
    manifest = root / "test.jsonl"
    start = process_time_ns()
    rows = [
        row(root, c, json.loads(line))
        for c, line in zip(CASES, manifest.read_bytes().splitlines(), strict=True)
    ]
    metadata = {
        "rows": rows,
        "inputs": {str(p): digest(p) for p in (manifest, Path(__file__).resolve())},
    }
    f = q / "policy/prefix.json"
    if not check:
        f.parent.mkdir(exist_ok=True)
        require(not f.exists(), "preserve prefix")
        write(f, {**metadata, "cpu_ns": process_time_ns() - start})
    stored = read(f)
    print("prefix CPU", stored.pop("cpu_ns") / 1e9, "sha", digest(f))
    require(stored == metadata, "changed prefix")


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    build(args.archive.resolve(), args.check)
