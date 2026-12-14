"""Reopen only named partition transitions observed in the four-contact optimum."""

import argparse

from paired_clades import ROOT, Union

ARCHIVE = ROOT.parent / "ogi-phylo-results"
SUITE = ARCHIVE / "atg-native.BSPHH5Oj"
SOURCES = (
    SUITE / "host/record-far/verify/witness.pb",
    ARCHIVE
    / "startmat-hamming-one.js9vnYuf/historical-best-graft-source-union/source.pb",
    SUITE / "donors/both-combined/witness.pb",
)
TARGET = SUITE / "donors/clade-contacts/verify/witness.pb"


def detect(donors, target):
    assert donors.identity == target.identity
    expected = {name: donors.states[u] for u, name in donors.leaves.items()}
    assert all(target.states[u] == expected[name] for u, name in target.leaves.items())
    by_part = {}
    for u in donors.groups:
        by_part.setdefault(donors.partitions[u], []).append(u)
    changes = []
    for u, slots in target.groups.items():
        parents = by_part[target.partitions[u]]
        for i, children in enumerate(slots):
            (v,) = children
            if v in target.leaves:
                continue
            kids = by_part[target.partitions[v]]
            if any(donors.groups[p][i].intersection(kids) for p in parents):
                continue
            assert donors.partitions[parents[0]][i] == donors.cover[kids[0]]
            changes.append((parents[0], i, kids[0]))
    changes.sort(key=lambda t: len(donors.cover[t[2]]))
    assert len(changes) == 4
    assert [(len(donors.cover[p]), len(donors.cover[v])) for p, _, v in changes] == [
        (31, 24),
        (124, 99),
        (209, 201),
        (1964, 292),
    ]
    for bit, (p, i, v) in enumerate(changes):
        print(
            "contact", 1 << bit, len(donors.cover[p]), len(donors.cover[v]), flush=True
        )
    return changes


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("masks", nargs="*", type=int)
    args = parser.parse_args()
    donors, target = Union(), Union()
    for path in SOURCES:
        donors.add(path)
    target.add(TARGET)
    changes = detect(donors, target)
    for mask in args.masks or range(16):
        assert 0 <= mask < 16
        for bit, (p, i, v) in enumerate(changes):
            slot = donors.groups[p][i]
            if mask & (1 << bit):
                slot.add(v)
            else:
                slot.discard(v)
        score, *_ = donors.chart("partition")
        gain = 59416 - score
        assert 0 <= gain <= mask.bit_count()
        assert gain == (mask.bit_count() if mask & 4 else int(mask == 11))
        print("mask", mask, "total", score, "gain", gain, flush=True)
