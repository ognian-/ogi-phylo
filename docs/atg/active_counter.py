"""Extend the d1 carry experiment with compact LPs and dormant repricing."""

import argparse
import json
from pathlib import Path

import memory_carry

MODES = {
    "full": [],
    "compact": ["--compact-out", "active.txt"],
    "restore": ["--compact-out", "active.txt", "--reactivate", "64"],
    "exhaust": ["--compact-out", "active.txt", "--reactivate", "65536"],
}


def check_index(folder):
    """Recheck pin, order, inclusion of all active cut inputs and bank size."""
    record = json.loads((folder / "result.json").read_text())
    stats = record["stats"]
    assert (
        stats["compact_published"] and stats["compact_work"] <= stats["discovery_work"]
    )
    assert stats["compact_bytes"] == (folder / "active.txt").stat().st_size
    header, *body = (folder / "active.txt").read_text().splitlines()
    tag, pin, size, count = header.split()
    assert tag == "ACTIVE1" and pin == record["bank"]
    assert int(size) == stats["bank_rows"]
    assert int(count) == len(body) == stats["compact_kept"]
    ids = []
    for line in body:
        tag, index = line.split()
        assert tag == "A" and 0 <= int(index) < int(size)
        ids.append(int(index))
    assert ids == sorted(set(ids))
    header, *data = (folder / "bank.txt").read_text().splitlines()
    n, cuts = map(int, header.split()[-2:])
    assert n + cuts == int(size) and len(data) == 2 * int(size)
    active = set(ids)
    for i in active:
        if i >= n:
            tag, _, k, *pairs = data[n + cuts + i].split()
            assert tag == "K" and len(pairs) == 2 * int(k)
            assert set(map(int, pairs[::2])) <= active
    print("kept", len(active), "restored", stats["compact_restored"], flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("reach", type=Path)
    parser.add_argument("binary", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("modes", choices=MODES, nargs="+")
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    args.binary = args.binary.resolve(strict=True)
    for mode in args.modes:
        memory_carry.ARMS[mode] = [*MODES[mode], "--carry", "--devex"]
        memory_carry.run(args, "d1", mode)
        if mode != "full":
            check_index(args.output / "d1" / mode)


if __name__ == "__main__":
    main()
