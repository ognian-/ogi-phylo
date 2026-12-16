"""Reconstruct new Startmat trajectories without opening future chart prices."""

import argparse
from pathlib import Path
from unittest.mock import patch

from d1_contacts import ARCHIVE, DIGESTS, SOURCES, Menu, Union, digest
from flow_natural import Names, dump
from qualify_joint import require

LATE = ARCHIVE / "startmat-59443-matched-frontiers"
EARLY = ARCHIVE / "startmat-59918-matched-current"
GRAFT = ARCHIVE / "startmat-hamming-one.js9vnYuf/full-graft-search/run/source.pb"
INPUTS = {
    "G": (GRAFT, "fc26bc0b106ee553558f2667a004d29b3cb20c57239aad627109af65dd77ac6d"),
    "H": (SOURCES[1], DIGESTS[1]),
    "P": (
        LATE / "pure-fixed/literal/winner.pb",
        "61de803636cb368d3bf38ec68993835c6a3653bccf4210913c865b9e15592604",
    ),
    "R": (
        LATE / "arms/grammar-repaired/cold/witness.pb",
        "bd69096cdb5b80f2292e348d4ebe7da6b1caa3beed1115d73412ad60ce920dc9",
    ),
    "S": (
        LATE / "arms/spr/cold/witness.pb",
        "4f0b951d2acbab9a8efe1a863c8c1f54c8905735a02c68dcf34fffa5d0b7ceea",
    ),
    "T": (
        EARLY / "arms/spr/cold/witness.pb",
        "e73954ed2704d01f87dadfc33a3b7d4346cb6e0b947735b28f1713b713aa2586",
    ),
    "U": (
        EARLY / "arms/grammar/cold/witness.pb",
        "2d0f88caa32668838acc30b9e05c88db13d31fe7f04943188b02f4c97a8406cb",
    ),
    "B": (SOURCES[2], DIGESTS[2]),
    "F": (SOURCES[0], DIGESTS[0]),
}
SEQUENCES = {"E": "GPRSBF", "K": "HSBFP", "L": "GPRFBS"}
EXTRA = {"J": "HUTFB"}


def pins(sequence):
    return {str(INPUTS[k][0].relative_to(ARCHIVE)): INPUTS[k][1] for k in sequence}


def reconstruct(base, lane):
    names = Names()
    u = Union()
    series = (SEQUENCES | EXTRA)[lane]
    paths = []
    for i, k in enumerate(series):
        path, h = INPUTS[k]
        require(digest(path) == h, "input digest")
        paths.append(path)
        u.add(path)
        dest = base / f"{lane}{i}.json"
        with patch("flow_natural.menu_for", lambda _: Menu(u)):
            snap = names.snapshot(paths, f"{lane}{i}")
        require(snap["inputs"] == pins(series[: i + 1]), "exposure")
        dump(dest, snap)
        print(dest, digest(dest), flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("out", type=Path)
    parser.add_argument("--lane", choices=list(SEQUENCES | EXTRA))
    args = parser.parse_args()
    args.out.mkdir(exist_ok=True, parents=True)
    for lane in [args.lane] if args.lane else SEQUENCES:
        reconstruct(args.out, lane)


if __name__ == "__main__":
    main()
