"""Fresh-process mixed capacity certificates, including torn and overdrawn claims."""

import random
import sys
import tempfile
from fractions import Fraction
from pathlib import Path

from shell_replay import certify, load_fixture, require, verify

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "docs/atg"))
from native_hybrid import attach


def exercise(binary, owner):
    # Three unit clauses on a triangle require at least two integral units
    # above 57. Half of each row packs 58.5 and has a mod-2 residual of 0.5.
    rng = random.Random(708)
    leaves = {str(i): bytes(rng.choice(b"AC") for _ in range(16)) for i in range(18)}
    load_fixture(owner / "source.pb", b"A" * 16, leaves, [tuple(leaves)])
    h, rows = certify(binary, owner)
    clauses = rows["topology_certify_structural_clause"]
    require(
        len(clauses) == 3 and h["structural_intrinsic"] == 57,
        "triangle fixture changed",
    )
    raw = (owner / "certify.stdout").read_text()
    proof = owner / "extended.txt"

    def replay(name, data, status="verified", work=100_000_000, version=5):
        proof.write_text(data)
        v, _ = verify(
            binary,
            owner,
            proof=proof.name,
            name=name,
            status=status,
            limits=(work, 64 << 20, 10_000),
        )
        if status == "verified":
            require(
                v["proof_version"] == version
                and v["lower_bound"] == 59
                and v["upper_bound"] == h["upper_bound"],
                v,
            )
        return v

    half = {"total": "117/2", "terms": [["c", i, 1, 2] for i in range(3)]}
    parity = attach(raw, half, 2, Fraction(1, 2))
    replay("parity", parity)
    terms = [["c", i, 1] for i in range(3)]
    cut = attach(raw, {"total": "59", "terms": [["g", [2, terms], 1, 1]]})
    replay("integer", cut)
    lines = []
    for line in cut.splitlines():
        if line.startswith("topology_certify S "):
            line = " ".join(
                t
                for t in line.split()
                if not t.startswith("hybrid_")
                or t.startswith(("hybrid_prior=", "hybrid_lower="))
            ).replace("proof_version=5", "proof_version=6")
            line += " hybrid_rows=7 hybrid_nodes=3"
        elif line.startswith("topology_certify_hybrid S "):
            line = line.replace(" n=1 d=1", " n=0 d=1")
        elif line.startswith("topology_certify_end S "):
            lines += [
                "topology_certify_hybrid S ordinal=4 kind=split index=0 k=0",
                "topology_certify_hybrid S ordinal=5 kind=leaf d=1 terms=3:1",
                "topology_certify_hybrid S ordinal=6 kind=leaf d=1 terms=3:1",
            ]
        lines.append(line)
    split = "\n".join(lines) + "\n"
    v = replay("split", split, version=6)
    stopped = replay("split-stop", split, "unresolved", work=v["work"] - 1)
    require(
        stopped["stop"] == "work_limit" and not stopped["globally_optimal"], stopped
    )
    bridge = attach(raw, {"total": "57", "terms": [["b", i, 1, 1] for i in range(3)]})
    replay("bridges", bridge)
    # A weaker packing must preserve the separate earlier proof.
    replay("weighted", attach(raw, {"total": "29", "terms": [["w", 0, 1, 1]]}))
    v = replay("bounded", cut, status="unresolved", work=1000)
    require(v["stop"] == "work_limit" and not v["globally_optimal"], v)
    mutations = (
        (split, "hybrid_nodes=3", "hybrid_nodes=1"),
        (split, "kind=split index=0 k=0", "kind=split index=0 k=999"),
        (split, "ordinal=5 kind=leaf d=1", "ordinal=5 kind=leaf d=2"),
        (
            split,
            "ordinal=6 kind=leaf d=1 terms=3:1",
            "ordinal=6 kind=leaf d=1 terms=3:0",
        ),
        (
            split,
            "ordinal=6 kind=leaf d=1 terms=3:1",
            "ordinal=6 kind=split index=1 k=0",
        ),
        (split, "kind=g index=2 n=0", "kind=g index=2 n=1"),
        (parity, "hybrid_prime=2", "hybrid_prime=4"),
        (parity, "hybrid_extra_numerator=1", "hybrid_extra_numerator=0"),
        (parity, "hybrid_numerator=117", "hybrid_numerator=118"),
        (parity, "hybrid_prior=59", "hybrid_prior=60"),
        (parity, "kind=c index=0 n=1 d=2", "kind=c index=0 n=2 d=2"),
        (cut, "terms=0:1,1:1,2:1", "terms=0:1,1:1,2:1,"),
        (cut, "terms=0:1,1:1,2:1", "terms=0:1,1:1,3:1"),
        (cut, "terms=0:1,1:1,2:1", "terms=0:1,1:1,1:1"),
        (cut, "kind=g index=2", "kind=g index=1"),
        (cut, "kind=c index=0", "kind=c index=99"),
        (cut, "hybrid_rows=4", "hybrid_rows=3"),
        (cut, "proof_version=5", "proof_version=3"),
        (cut, "hybrid_lower=59", "hybrid_lower=58"),
        (cut, "ordinal=3 kind=g", "ordinal=4 kind=g"),
        (bridge, "kind=b index=0", "kind=m terms=0:0,1:0 index=1"),
        (bridge, "kind=b index=0 n=1 d=1", "kind=b index=0 n=2 d=1"),
    )
    for i, (frame, before, after) in enumerate(mutations):
        require(frame.count(before) == 1, before)
        replay(f"reject-{i}", frame.replace(before, after), status="invalid")


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as directory:
        exercise(Path(sys.argv[1]).resolve(), Path(directory))
