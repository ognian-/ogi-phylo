"""Count direct hybrid payments for new rows absent from other arms' banks."""

import argparse
from pathlib import Path

import geo_panel as ep
import numpy as np
from frontier_actions import digest, read, require
from memory_spectral import SEEDS, rr
from memory_spectral_native import ARMS


def main(m, check):
    root = m / "spectral"
    pins = {str(Path(__file__)): digest(Path(__file__))}
    found = []
    for case in ("d6", "d10"):
        banks = {}
        for arm in ARMS:
            path = root / "native" / case / arm / "bank.txt"
            raw = rr.banks.load(path)
            a = raw.rows
            banks[arm] = {
                (tuple(sorted(a.indices[i:j])), int(b))
                for i, j, b in zip(a.indptr[:-1], a.indptr[1:], raw.rhs, strict=True)
                if np.all(a.data[i:j] == 1)
            }
            pins[str(path)] = digest(path)
        for arm in ARMS:
            proof = root / "native" / case / arm / "proof.txt"
            log = root / case / str(SEEDS[0]) / arm / "trajectory.json"
            for p in (proof, log):
                pins[str(p)] = digest(p)
            offered = {
                (tuple(k), b)
                for stage in read(log)["records"]
                for k, b, _ in stage["outcomes"]
            }
            _, weights, _, _, _ = rr.response_proof.residue.read_receipt(proof)
            used = set()
            for line in proof.read_text().splitlines():
                if not line.startswith("topology_certify_hybrid S "):
                    continue
                meta = dict(x.split("=", 1) for x in line.split()[2:])
                if meta["kind"] == "w" and int(meta["n"]) > 0:
                    a, b = weights[int(meta["index"])]
                    if set(a.values()) == {1}:
                        used.add((tuple(sorted(j - 1 for j in a)), b))
            used &= offered
            require(used <= banks[arm], "receipt row absent")
            others = set().union(*(v for k, v in banks.items() if k != arm))
            found.append(
                {
                    "case": case,
                    "arm": arm,
                    "paid": len(used),
                    "missing_direct": len(used - banks["direct"]),
                    "missing_history": len(used - banks["history"]),
                    "unique": len(used - others),
                }
            )
    data = ep.tsv(found)
    print(data.decode())
    ep.publish(
        root / "overlap",
        {
            "payments.tsv": data,
            "check.json": ep.encode({"inputs": pins, "table": ep.sha(data)}),
        },
        check,
    )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    main(args.archive.resolve(), args.check)
