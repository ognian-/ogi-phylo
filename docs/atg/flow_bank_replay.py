"""Reconstruct selected mixed proposals and send them to a pinned, unchanged verifier."""

import argparse
import json
import shutil
import subprocess
from fractions import Fraction
from hashlib import sha256
from math import ceil
from pathlib import Path

import geo_residue_archive as ar
import hybrid
import native_hybrid

ROOT = hybrid.ARCHIVE
BIN = (ROOT / "atg-survive.CYM2Q0qV/final/install/bin/larch3").resolve()


def verify(proposal, out, binary):
    assert __debug__
    out.mkdir(exist_ok=False, parents=True)
    ((name, record),) = json.loads(proposal.read_text()).items()
    if name == "d4":
        x = ar.alternate(ROOT, ar.WIDTH, out)
        premise = ROOT / ar.WIDTH
    else:
        x = hybrid.Ledger(name)
        premise = ROOT / "topology-native-port.XbBPZMJT/panel-private-qualified" / name
    hybrid.replay(x, record, [2, 3, 5])
    total, *system = hybrid.exact(x.base, x.decode(record["terms"]))
    options = [(Fraction(0), 0)]
    for p in (2, 3, 5):
        try:
            options.append((hybrid.mod_extra(*system, p)[0], p))
        except OverflowError:
            pass
    extra, prime = max(options)
    if ceil(total) == ceil(total + extra):
        extra, prime = Fraction(0), 0
    receipt = native_hybrid.attach(
        (premise / "certify.stdout").read_text(), record, prime, extra
    )
    (out / "proof.txt").write_text(receipt)
    shutil.copyfile(proposal, out / "proposal.json")
    shutil.copyfile(premise / "source.pb", out / "source.pb")
    script = 'load(S,"source.pb");\ntopology_verify(S,"proof.txt",120000000000,4294967296,240000);\n'
    (out / "verify.l3").write_text(script)
    argv = [
        str(binary.resolve()),
        "--script-mode",
        "submission",
        "--script",
        "verify.l3",
    ]
    proc = subprocess.run(argv, check=False, cwd=out, capture_output=True, text=True)
    (out / "verify.stdout").write_text(proc.stdout)
    (out / "verify.stderr").write_text(proc.stderr)
    print(proc.stdout, flush=True)
    proc.check_returncode()
    (line,) = [
        j for j in proc.stdout.splitlines() if j.startswith("topology_verify S ")
    ]
    info = dict(v.split("=", 1) for v in line.split()[2:])
    assert (
        info["status"] == "verified"
        and info["accepted"] == "1"
        and info["proof_version"] == "5"
    )
    assert int(info["lower_bound"]) == ceil(total + extra)
    assert (
        int(info["upper_bound"]) == x.header["upper_bound"] and info["actual_ua"] == "0"
    )
    pins = {
        str(path): sha256(path.read_bytes()).hexdigest()
        for path in [binary, premise / "certify.stdout", *sorted(out.iterdir())]
    }
    (out / "check.json").write_text(
        json.dumps({"info": info, "argv": argv, "sha256": pins}, indent=2) + "\n"
    )


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("proposal", type=Path)
    parser.add_argument("out", type=Path)
    parser.add_argument("--binary", type=Path, default=BIN)
    args = parser.parse_args()
    verify(args.proposal, args.out, args.binary)
