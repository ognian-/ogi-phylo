"""Check the exact d7 challenger against each retained bank and the natural witness."""

import argparse
import json
from pathlib import Path

import construct_records_bank as banks
import numpy as np
from directed_oracle import native, parse_tree
from frontier_actions import digest, require
from resume_bridge_cap import excess

POOLS = {
    "four": (5646, "c66b0f7b5bb1d6a58e67396abf160bc6a80c9d44e03f7a0930d667ef85bdca1b"),
    "short": (9302, "28dcc65ab6cb35b94b8b1865dbc64b90e1a93fcb3d61eaa3287e173bcc7e9265"),
    "nine": (6348, "799ca89eecb3cdc4ff391e48a44fcfc64edb2450700e7a5b1e8550d432078779"),
    "thirteen": (
        3068,
        "04e0bc18d60035ac843673e14e9100d4507d6a9469862f49e937152241ff406c",
    ),
}
SITES = (3760, 5834, 6392, 7046, 10955, 11660)
COLUMNS = tuple(i - 1 for i in SITES)


def recovered_debit(source):
    graph = native(source)
    obs, *_ = parse_tree(graph)
    require(len(obs) == 105, "named tips")
    ref = tuple(1 << b"ACGT".index(graph.reference[j]) for j in COLUMNS)
    words = {ref}
    for entries in obs.values():
        row = dict(entries)
        words.add(tuple(row.get(i, v) for i, v in zip(SITES, ref, strict=True)))
    floors = [len(set(col)) - 1 for col in zip(*words, strict=True)]
    require(len(words) == 19 and floors == [1, 1, 1, 1, 2, 1], "projected observations")
    h = len(words) - 1 - sum(floors)
    require(h == 11, "recovered debit")
    return h


def final_bank(folder, p, h):
    path = folder / "done/d7/bank.txt"
    require(
        digest(path)
        == "1447f474c5fa5d8dc84029932d5a9424b8924d7107148d15a6a0e0a4353df9d6",
        "final bank",
    )
    b = banks.load(path)
    require(
        b.rows.shape == (21204, 21832) and b.base == 3076 and b.sites == 15585,
        "bank dimensions",
    )
    # The new primitive is inserted before all existing cut rows. Removing
    # its integer image and recipe must recover the previous bank verbatim.
    before = (folder / "win/d7/bank.txt").read_bytes().splitlines()
    after = path.read_bytes().splitlines()
    require(before[0] == b"BANK1 15585 21832 3076 20691 512", "prior shape")
    require(after[0] == b"BANK1 15585 21832 3076 20692 512", "new shape")
    ordinal = 20691
    require(after.pop(1 + 21204 + ordinal) == b"P 0 4547 0", "weight recipe")
    require(
        after.pop(1 + ordinal)
        == ("R 11 1 6 " + " ".join(f"{j} 1" for j in COLUMNS)).encode(),
        "integer row",
    )
    require(after[1:] == before[1:], "other rows or recipes changed")
    margins = b.evaluate(p)[:, 0]
    require(
        np.flatnonzero(margins < 0).tolist() == [ordinal] and margins[ordinal] == -1,
        "survivor exclusion",
    )
    require(int(b.rhs[ordinal]) == h, "recovered price")
    print("Final bank rejected the point only at primitive", ordinal, "by one unit")


def check(q):
    folder = q / "bridge"
    witness = q.parent / "atg-construct.Ds7nvgQZ/natural/d7/run/witness.pb"
    point = folder / "survivor.txt"
    require(
        digest(point)
        == "4f5c4d5fabc432974eda60eb1a2c97f97a265a10b812ed35f55b1294d46c5197",
        "assignment",
    )
    require(
        digest(folder / "win/d7/bank.txt")
        == "3b4bf67962c2b56337dea2fb844ab7296f998c2c19d42b574b9096c7de11582b",
        "last bank",
    )
    p = banks.decode(point.read_bytes(), b"POINTS2")
    source = folder / "done/d7/source.pb"
    require(
        digest(source)
        == digest(folder / "d7fromstar/source.pb")
        == "f55809af6148a7acd5fe52b5061b3629e52101905de433f39c8d3dabdd70afe3",
        "source",
    )
    original, base = excess(source, witness)
    require(base + int(original.sum()) == 4247, "natural tree")
    for tag in ("d7fromstar", "six/d7", "nine/d7", "almost/d7", "win/d7"):
        b = banks.load(folder / tag / "bank.txt")
        require(b.base == base and b.sites == len(original), "coordinates")
        require(b.verify(p).tolist() == [4246], "assignment")
        print(tag, b.rows.shape[0], "rows satisfied")
    target = p[0, : len(original)]
    delta = [
        (int(i + 1), int(original[i]), int(target[i]))
        for i in np.flatnonzero(original != target)
    ]
    require(
        delta == [(14, 0, 1), (17, 0, 1), (4975, 3, 2), (6392, 4, 3), (8684, 8, 7)],
        "changed discrepancy",
    )
    print(delta)
    # Earlier all-tip proposal files use zero-based sites, unlike proof.txt.
    h = recovered_debit(source)
    violations = []
    for name, (size, pin) in POOLS.items():
        path = folder / f"{name}.json"
        require(digest(path) == pin, f"{name} archive changed")
        pool = json.loads(path.read_bytes())
        require(len(pool) == size, f"{name} pool size")
        for i, (indices, rhs) in enumerate(pool):
            paid = sum(int(target[j]) for j in indices)
            if paid < rhs:
                violations.append((name, i, tuple(indices), paid, rhs))
        print(name, len(pool), "proposals")
    require(violations == [("short", 5967, COLUMNS, 10, h)], "unique violated proposal")
    print("One violation", violations[0])
    final_bank(folder, p, h)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    check(cli.parse_args().archive.resolve())
