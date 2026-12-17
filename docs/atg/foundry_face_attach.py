"""Publish the four-step d3/d4 oracle checkpoints on their cold premises."""

import argparse
import tempfile
import time
from pathlib import Path

import construct_records_pack as refit
import numpy as np
from construct_records import encode, inputs
from foundry_face import ARCHIVE, Game, digest, require


def attach(out, archive, case, check):
    path = out / case
    src = path / "bank.txt"
    t = time.process_time()
    frame = np.load(path / "frame-003.npz")
    permitted = np.union1d(frame["active"], frame["bundle"])
    require(
        np.isin(np.flatnonzero(frame["payment"] > 0), permitted).all(),
        "foreign support",
    )
    obj = refit.charge(src, Game(src).bank, frame["payment"])
    spec = next(s for s in inputs(archive) if s["case"] == case)
    binary = archive / ARCHIVE / "release/install/bin/larch3"
    meta = {"binary": digest(binary), "bank": digest(src), "solution": obj}
    cpu = time.process_time() - t
    with tempfile.TemporaryDirectory() as tmp:
        target = path / "native"
        folder = Path(tmp) if check else target
        (folder / "logs").mkdir(parents=True)
        (folder / "four").mkdir()
        (folder / "four" / "solution.json").write_bytes(encode(meta))
        wall = time.monotonic()
        result = refit.publish(archive, folder, binary, spec, "four", obj)
        if check:
            for file in (folder / "four").iterdir():
                require(
                    digest(file) == digest(target / "four" / file.name),
                    "changed native proof",
                )
        else:
            (target / "times.json").write_bytes(
                encode({"refit_cpu": cpu, "publish_wall": time.monotonic() - wall})
            )
        return result


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("out", type=Path)
    p.add_argument("cases", nargs="+", choices=["d3", "d4"])
    p.add_argument("--archive", type=Path, default=Path("../ogi-phylo-results"))
    p.add_argument("--check", action="store_true")
    a = p.parse_args()
    for c in a.cases:
        attach(a.out, a.archive.resolve(), c, a.check)
