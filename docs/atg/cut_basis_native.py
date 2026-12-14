"""Check the optional native d10 cut-basis filter and the archived wide survivors."""

import hashlib
import json
import subprocess
import sys

from cut_basis import FIXTURE, fixture


def wide_survivors():
    """Replay the positive-edge conditions for the three archived wide witnesses."""
    if not __debug__:
        raise RuntimeError("Run with assertions enabled")
    directory = FIXTURE.parents[1] / "topology-d10-remaining-proof.h07YktQK/wide"

    def load(name, digest):
        data = (directory / name).read_bytes()
        if hashlib.sha256(data).hexdigest() != digest:
            raise ValueError(f"unexpected wide fixture {name}")
        return json.loads(data)

    scopes = load("wide.json", "658af329d8b2ba5dafa42c877a5b63ef435728a00dda7a6a2ca183350f1780b6")
    saved = load("distinct-prefix-stream.json", "be47cf2671a9ac7d185c4afa70e33c85717309eb90b841584a7889489c5d074d")
    assert saved["target"] == scopes["target"] == 603
    for label in ("12--", "12++", "13+-"):
        scope = scopes["cases"][label]["final_scope"]
        required = {int(mask, 16) for mask in scope["required"]}
        forbidden = {int(mask, 16) for mask in scope["forbidden"]}
        witness = saved["metrics"][label]["witness"]
        support = witness["graph"]
        sides = list(support["groups"])
        assert len(sides) == len(support["genomes"]) == 74
        assert len(witness["edges"]) == support["score"] == 73
        assert support["universe"] == (1 << 298) - 1
        (root,) = (i for i, mask in enumerate(sides) if mask & (1 << 297))
        adjacency = [[] for _ in sides]
        for i, j in witness["edges"]:
            diff = support["genomes"][i] ^ support["genomes"][j]
            assert ((diff | diff >> 1) & 0x5555555555555555).bit_count() == 1
            adjacency[i].append(j)
            adjacency[j].append(i)
        parent = {root: root}
        order = [root]
        for i in order:
            for j in adjacency[i]:
                if j == parent[i]:
                    continue
                assert j not in parent
                parent[j] = i
                order.append(j)
        assert len(order) == len(sides)
        for i in reversed(order[1:]):
            side = sides[i]
            assert side not in forbidden
            assert all(side & cut in (0, side, cut) for cut in required)
            assert not side & sides[parent[i]]
            sides[parent[i]] |= side
        assert sides[root] == support["universe"]
        print(label, "score", support["score"], "required", len(required), "forbidden", len(forbidden))


def native(test):
    fixture()  # Check the immutable input hash before passing it to the native test.
    log = subprocess.check_output([test, str(FIXTURE)], text=True)
    print(log, end="")
    baseline, filtered = log.splitlines()

    def fields(line):
        return {key: int(value) for key, value in (pair.split("=") for pair in line.split())}

    before = fields(baseline)
    after = fields(filtered.removeprefix("basis "))
    assert before["complete"] == after["complete"] == 1
    assert before["families"] == after["families"] == after["checked"] == after["vetoed"] == 45
    assert before["shapes"] == 146409
    assert (after["single"], after["pair"]) == (301, 14)
    assert after["ranks"] == 983
    assert after["edge_sets"] == after["shapes"] == 0


if __name__ == "__main__":
    if not __debug__:
        raise RuntimeError("Run with assertions enabled")
    if len(sys.argv) != 2:
        raise SystemExit("Pass the path to test_topology_certify_near_floor")
    native(sys.argv[1])
    wide_survivors()
