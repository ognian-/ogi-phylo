"""Recheck an exported Startmat exchange, including restored coordinates.

Run independently of native code. An archived receipt supplies the original
partition and traversal, never the projected points or either claimed floor.
"""

import argparse
import json
import subprocess
from pathlib import Path

from exchange import check_groups, project
from pair_cover import verify
from qualify_shells import PANEL, inputs
from shells import pack, panel_case, proof_input, summarize


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--panel", type=Path, default=PANEL)
    parser.add_argument("--proof", type=Path, required=True)
    parser.add_argument(
        "--check", type=Path, required=True, help="compiled check_shells.cpp"
    )
    parser.add_argument("--expect", type=int, help="require this combined floor")
    args = parser.parse_args()
    source, _, _, entry = inputs(args.panel, "startmat")
    header, _, full, old = panel_case(source.parent)
    assert len(full) == 33040 and () in full and len(old) == 6105
    assert header["observations_sha256"] == entry["identity"]["observations_sha256"]
    proof = json.loads(args.proof.read_text())
    assert set(proof) <= {"sites", "restored", "pairs"}
    extra, restored = proof["sites"], proof.get("restored", [])
    for ids in (extra, restored):
        assert all(type(s) is int and 1 <= s <= header["sites"] for s in ids)
        assert ids == sorted(set(ids))
    assert not old.intersection(extra) and set(restored) <= old
    sites = (old - set(restored)) | set(extra)

    # Check every cycle twice, by sparse union-find and dense allele supports.
    # Only the latter floor, with integer rounding inside each disjoint
    # triangle, is compared to the native result.
    pair_floor = verify(full, sites, proof["pairs"])
    group_floor = check_groups(full, sites, proof["pairs"])
    kept = project(full, sites)
    layers = pack(kept, 12)
    n, _, picks, floor, digest = summarize(kept, layers)
    checked = subprocess.run(
        [args.check.resolve(strict=True)],
        input="".join(proof_input(kept, layers)),
        text=True,
        stdout=subprocess.PIPE,
        check=True,
    )
    assert int(checked.stdout) == floor
    total = floor + group_floor
    print(f"added={len(extra)} restored={len(restored)}")
    print(f"kept_distinct={n} shells={picks} digest={digest}")
    print(
        f"retained_floor={floor} one_round={pair_floor} group_floor={group_floor} total={total}"
    )
    if args.expect is not None:
        assert total == args.expect, (total, args.expect)


if __name__ == "__main__":
    if not __debug__:
        raise RuntimeError("Run with assertions enabled")
    main()
