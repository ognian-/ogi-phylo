"""Two additional Startmat sequences including stronger donors before the final step."""

import argparse
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path
from unittest.mock import patch

import response_history_frames as frames
from d1_contacts import DIGESTS, SOURCES, SUITE, digest
from qualify_joint import require

ARRIVALS = {
    "C": (
        "native/witness.pb",
        "transfer/witness.pb",
        "best/witness.pb",
        "auto-live/witness.pb",
    ),
    "D": (
        "donors/union-3/witness.pb",
        "donors/union-transfer/witness.pb",
        "alternate/round-1/current-pairs.pb",
        "alternate/round-1/current-portfolio.pb",
    ),
}
PINS = {
    "native/witness.pb": "f612866ed7469731e89920abed410a2d4482a53fbfa4d41401c61f1ae866c2c7",
    "transfer/witness.pb": "c75107b71bebc68e9a2df69a96eea5a8e51d76af4dd05b22089a8204d276a61d",
    "best/witness.pb": "efec32aed43440d26d5fdbb71176f7d5174adeaa331c3d89cb3bfa874bbbda14",
    "auto-live/witness.pb": "f50c8b6d8b842ea045830922ebc6c9bef0b1ccfeaa50c3566198ba47264a1885",
    "donors/union-3/witness.pb": "5e446ae5cf2aad54d9e287e3456323ae94761b6267f3bef6679b48fee456683d",
    "donors/union-transfer/witness.pb": "c4c4c42a74f275b3251b1a1a76abb3ba68b5ad58a807f7fb67aaefc5147f23b4",
    "alternate/round-1/current-pairs.pb": "915065c5ba13a0c675d4b4d419b95d4f313708610d39d65983db724f1471830e",
    "alternate/round-1/current-portfolio.pb": "81eb9240e53f967c120d6aeca57900dca9a5715a2517fd5ac223a8d60f731065",
}


def paths(lane, n):
    sources = [SOURCES[1]]
    require(digest(sources[0]) == DIGESTS[1], "founder mismatch")
    for title in ARRIVALS[lane][:n]:
        path = SUITE / title
        require(digest(path) == PINS[title], "witness mismatch")
        sources.append(path)
    return sources


def build(job):
    with patch.multiple(frames, PATHS=ARRIVALS, paths=paths):
        frames.build(job)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("out", type=Path)
    args = parser.parse_args()
    args.out.mkdir(exist_ok=True, parents=True)
    require(not set(PINS.values()) & set(frames.PINS.values()), "donor overlap")
    with ProcessPoolExecutor(2) as workers:
        list(workers.map(build, [(lane, args.out / lane) for lane in ARRIVALS]))


if __name__ == "__main__":
    main()
