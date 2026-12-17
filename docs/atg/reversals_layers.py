"""End-to-end d10 distance audit, starting with a fresh native verification."""

import argparse
import json
import sys
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory

from frontier_actions import require
from futures_layers import anchor

HERE = Path(__file__).resolve().parent


def verify(bundle, binary, work):
    # Reconstruct the reference vector from a physical witness, including UA.
    t = work / "site629.txt"
    anchor(bundle, t)
    small = work / "transfers.so"
    large = work / "quadruples.so"
    compile_flags = ["g++", "-std=c++20", "-O3", "-march=native", "-shared", "-fPIC"]
    run(
        [
            *compile_flags,
            HERE / "futures_branch.cpp",
            HERE / "repairs_branch_moves.cpp",
            "-o",
            small,
        ],
        check=True,
    )
    run([*compile_flags, HERE / "reversals_branch.cpp", "-o", large], check=True)
    enum = work / "checked"
    run(
        [
            sys.executable,
            "-Bu",
            HERE / "reversals_branch.py",
            binary,
            large,
            small,
            bundle,
            t,
            enum,
        ],
        check=True,
    )
    index = enum.with_suffix(".json")
    audit = json.loads(index.read_bytes())
    require(
        audit["E01"] == audit["E2"]["count"] == 0
        and audit["E3"]["count"] == 3
        and audit["E4"]["count"] == 58
        and audit["E4"]["stats"][0] == 100_290_905,
        "different enumeration",
    )
    out = work / "post.json"
    run(
        [
            sys.executable,
            "-Bu",
            HERE / "reversals_branch_after.py",
            bundle,
            index,
            t,
            bundle / "paths.json",
            out,
            bundle / "cords.json",
            bundle / "multi.json",
            bundle / "expand.json",
            "--cases",
            bundle / "cases.json",
        ],
        check=True,
    )
    result = json.loads(out.read_bytes())
    require(
        len(result["E4"]) == len(result["unresolved"]) == 14
        and result["unresolved"]
        == json.loads((bundle / "remaining.json").read_bytes()),
        "unexpected surviving vectors",
    )
    print("Every 628 tree has E >= 4. At E = 4 there are 14 remaining cost vectors.")


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("bundle", type=Path)
    cli.add_argument("binary", type=Path)
    args = cli.parse_args()
    with TemporaryDirectory() as tmp:
        verify(args.bundle.resolve(), args.binary.resolve(), Path(tmp))
