"""Bind the 15 selected bank IDs to ordinary ordinals in the covered v6 receipt."""

import sys
from pathlib import Path

from construct_records import encode, require, sha
from preserve_branch import bi
from stitches_branch import read


def run(root):
    proof = root / "covered/proof.txt"
    data = read(root / "total.json")
    audit = read(root / "covered/audit.json")
    require(
        sha(proof.read_bytes()) == audit["proof"] and audit["lower"] == 628, "receipt"
    )
    selected = set(data["selected"])
    allrows = bi.terms(read(root / "reprice.tree")) | selected
    extra = sorted(i for i in allrows if i >= read(root / "end.info")["prior"])
    lines = proof.read_text().splitlines()
    normal = [
        s
        for s in lines
        if s.startswith("topology_certify_hybrid ")
        and " kind=g " not in s
        and " kind=leaf " not in s
        and " kind=split " not in s
    ]
    first = len(normal) - len(extra)
    binds = {}
    for i in sorted(selected):
        ordinal = first + extra.index(i)
        line = normal[ordinal]
        require(f"ordinal={ordinal} " in line, "ordinal")
        binds[i] = line
    covered = set().union(*(set(data["hits"][str(i)]) for i in selected))
    require(covered == set(range(data["all"])), "full cover")
    print("verified ordinal count", len(binds), "coverage", len(covered))
    (root / "covered/ordinals.json").write_bytes(
        encode({"proof": audit["proof"], "rows": binds})
    )


if __name__ == "__main__":
    run(Path(sys.argv[1]))
