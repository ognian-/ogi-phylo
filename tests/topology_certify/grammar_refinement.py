"""Reconstruct a score-only refinement proof on a named grammar owner."""

import argparse
import re
import shutil
import tempfile
from pathlib import Path

from grammar_joint_cli import clades, run, shapes
from joint_cli import check_literal, joint
from repl import binary_shapes, load_fixture, receipt, require, score_tree


def fixture(root):
    # The four nonreference tips determine the optimum. Suppress any
    # extra leaves for a lower bound, or add reference tips at the UA
    # end for an attainment. Padding forces the subset chart, and 48
    # active columns exceed the small connector's site limit.
    ref = b"A" * 48
    leaves = {
        tip: word * 12 + (b"C" if tip in "ab" else b"A") * 12
        for tip, word in zip("abcd", (b"CCC", b"CAA", b"ACA", b"AAC"))
    }
    minimum = min(score_tree(t, leaves, ref)[0] for t in binary_shapes(tuple(leaves)))
    founder = (("a", "c"), ("b", "d"))
    for tip in "efghi":
        leaves[tip] = ref
        founder = (founder, tip)
    require((minimum, score_tree(founder, leaves, ref)[0]) == (72, 84), minimum)
    return load_fixture(root / "source.pb", ref, leaves, [founder]), ref, leaves


def exercise(binary, root):
    source, ref, leaves = fixture(root)
    ordinary = root / "ordinary"
    result, _ = joint(binary, source, ordinary, status="optimal")
    prior = ordinary / result["upper_proof"]
    header, rows = receipt((prior / "proof.txt").read_text())
    require(header["incumbent"] == "refinement" and not header["ua_available"], header)
    require(header["upper_bound"] == 72 and result["best_checked"]["TOTAL"] == 84, result)
    (chart,) = rows["topology_certify_refinement"]
    require(chart["chart"] and chart["minimum_available"] and chart["minimum"] == 72, chart)
    scope = rows["topology_certify_reprice"][chart["attempt"]]
    require(scope["required"] and scope["forbidden"], scope)

    for label, args in (("fresh", []), ("imported", ["--prior", prior])):
        out = root / label
        data, events, saved = run(binary, source, out, *args, rounds=0)
        require(data["lower_bound"] == data["upper_bound"] == 72, data)
        require(data["best_checked"]["TOTAL"] == 72 and data["witness_gap"] == 0, data)
        require(check_literal(out / "witness.pb", data) == (72, 0), data)
        if args:
            proofs = [e for e in events if e["event"] == "proof"]
            require(proofs[0]["verified"] and proofs[0]["reason"] == "prior", proofs)
        recoveries = [e for e in events if e["event"] == "recovery"]
        require(
            [e["method"] for e in recoveries if e["recovered"]] == ["refinement"],
            recoveries,
        )
        (tree,) = shapes(out / "witness.pb")
        cuts = clades(tree)
        require(frozenset("ab") in cuts, cuts)
        require(not cuts.intersection((frozenset("ac"), frozenset("bd"))), cuts)
        require(score_tree(tree, leaves, ref)[0] == 72, tree)
        # The recovered right and the old derivation must coexist.
        require(shapes(source) | {tree} <= shapes(saved / "source.pb"), tree)

    # Failure to reconstruct a tree cannot erase a verified score or
    # relabel the old witness with the score of the unmaterialized tree.
    capped, _, saved = run(
        binary, source, root / "capped", "--prior", prior, "--recovery-work", "1"
    )
    require(capped["lower_bound"] == capped["upper_bound"] == 72, capped)
    require(capped["best_checked"]["TOTAL"] == 84 and capped["witness_gap"] == 12, capped)
    require(capped["recovery_stop"] == "resource_limit" and not capped["recoveries"], capped)
    require(shapes(saved / "source.pb") == shapes(source), capped)

    # Replace the required ab cut with the forbidden ac cut. The prior
    # must pass independent verification before it can sponsor recovery.
    corrupt = root / "corrupt"
    shutil.copytree(prior, corrupt)
    proof = corrupt / "proof.txt"
    altered, count = re.subn(
        r"(^topology_certify_reprice_cut S .*? mask=)3\b",
        r"\g<1>5",
        proof.read_text(),
        count=1,
        flags=re.MULTILINE,
    )
    require(count == 1, "missing required ab mask")
    proof.write_text(altered)
    run(binary, source, root / "rejected", "--prior", corrupt, status="invalid")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("binary", type=Path)
    args = parser.parse_args()
    with tempfile.TemporaryDirectory() as tmp:
        exercise(args.binary.resolve(strict=True), Path(tmp).resolve())
    print("Joint refinement traceback, named attainment and replay passed")
