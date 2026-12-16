"""Cross-check whole native d7 archives against two saved integral covers."""

import argparse
from pathlib import Path

import construct_records_bank as banks
import numpy as np
from active_growth import lineage
from construct_records import encode, require, sha


def main(root):
    points = np.vstack(
        [
            banks.decode((root / t / "integer-cover.txt").read_bytes(), b"POINTS2")
            for t in ("finish", "wider")
        ]
    )
    labels = None
    evidence = {}
    # Adding one unit on the unique shared site repairs the two different
    # single-row misses, starting with the cheaper cover.
    repaired = points[0].copy()
    repaired[7408] += 1
    test = np.vstack([points, repaired])
    for tag in (
        "finish",
        "parity",
        "wider",
        "polish",
        "bridge",
        "probe",
        "six",
        "nine",
        "pure",
        "brief",
        "deepen",
    ):
        list(lineage(root, tag))
        path = root / tag / "bank.txt"
        bank = banks.load(path)
        if labels is None:
            labels = bank.labels
        require(
            bank.labels == labels and bank.sites == 15585 and bank.columns == 21832,
            "column identity",
        )
        require(bank.objective(test).tolist() == [4245, 4246, 4246], "budget")
        residual = bank.evaluate(test)
        require(np.all(residual[:, 2] >= 0), "joint cover")
        misses = [np.flatnonzero(col < 0).tolist() for col in residual.T]
        evidence[tag] = {
            "bank": sha(path.read_bytes()),
            "rows": len(bank.rhs),
            "misses": misses,
        }
        print(tag, [len(x) for x in misses], flush=True)
    (root / "joint.txt").write_bytes(banks.wire(repaired[None, :]))
    (root / "cross.json").write_bytes(encode(evidence))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("root", type=Path)
    main(cli.parse_args().root)
