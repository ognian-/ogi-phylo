"""Join a new tree and its historical all-topologies proof using two native owners."""

import argparse
import gzip
import json
import subprocess
import sys
import tarfile
from io import BytesIO
from pathlib import Path
from tempfile import TemporaryDirectory

from construct_records import encode, read, require, sha, tab
from turns_ledger import INTERVALS

COMMAND = "joint --source tree/source.pb --prior floor --prior tree --rounds 0 --proof-candidates 0 --proof-total-work 1 --verify-total-work 1 --proof-preflight --out joined"


def kit(study, case, price):
    spec = next(
        s
        for s in tab(read(Path(__file__).with_name("cursors_intervals.tsv"), INTERVALS))
        if s["case"] == case
    )
    floor = int(spec["lower"])
    require(floor <= price < int(spec["upper"]), "no improvement")
    name = f"{case}-{floor}-{price}"
    payload = {}
    tree = study / "trees" / f"{case}-{price}"
    for file, key in (
        ("source.pb", "lower_source_file_sha256"),
        ("proof.txt", "lower_proof_sha256"),
    ):
        payload["floor/" + file] = read(
            study.parent / spec["lower_owner"] / file, spec[key]
        )
        payload["tree/" + file] = (tree / file).read_bytes()
    payload["REPLAY.md"] = f"""# Verify both endpoints for {case}

The new tree owns {price} and the historical proof establishes {floor} on
the same observations. Use a public Larch3 build and a fresh directory.

~~~sh
sha256sum --quiet -c SHA256SUMS
larch3 {COMMAND}
~~~

Require verified_proofs=2, lower_bound={floor} and upper_bound={price}.
The expected exit code is {3 if price > floor else 0}. The folder joined
contains the two replayed proofs and the checked tree witness.pb. The
global interval includes the reference edge with free internal states.
""".encode()
    payload["SHA256SUMS"] = "".join(
        f"{sha(v)}  {k}\n" for k, v in sorted(payload.items())
    ).encode()
    base = study / "release"
    result = base / ("larch3-" + name + ".tar.gz")
    with (
        gzip.GzipFile(result, "wb", mtime=0) as stream,
        tarfile.open(fileobj=stream, mode="w") as archive,
    ):
        for path, raw in sorted(payload.items()):
            entry = tarfile.TarInfo(name + "/" + path)
            entry.size = len(raw)
            archive.addfile(entry, BytesIO(raw))
    binary = base / "install/bin/larch3"
    verifier = base / "install/share/larch3/larch3_joint_replay.py"
    with TemporaryDirectory() as tmp:
        with tarfile.open(result, "r:gz") as archive:
            archive.extractall(tmp, filter="data")
        wd = Path(tmp) / name
        subprocess.run(["sha256sum", "--quiet", "-c", "SHA256SUMS"], cwd=wd, check=True)
        run = subprocess.run([binary, *COMMAND.split()], cwd=wd, check=False)
        require(run.returncode == (3 if price > floor else 0), "joint exit")
        audited = json.loads(
            subprocess.check_output(
                [sys.executable, "-B", verifier, "joined", "--larch3", binary], cwd=wd
            )
        )
        require(
            (audited["lower_bound"], audited["upper_bound"], audited["proofs"])
            == (floor, price, 2)
            and all(
                audited[k] == spec[k]
                for k in ("observations_sha256", "reference_sha256")
            )
            and (wd / "joined/witness.pb").read_bytes() == payload["tree/source.pb"],
            "joined interval",
        )
        (base / (name + ".json")).write_bytes(encode(audited))
        print(name, sha(result.read_bytes()))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("study", type=Path)
    cli.add_argument("case")
    cli.add_argument("upper", type=int)
    args = cli.parse_args()
    kit(args.study.resolve(), args.case, args.upper)
