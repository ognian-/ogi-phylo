"""Cross-check paired donor labeling, topology agreement and chart recombination."""

import itertools
import json
import random
import sys
import tempfile
from pathlib import Path

from joint_cli import check_literal, invoke, replay
from repl import load_fixture, require, score_tree


def run(exe, root):
    rng = random.Random(9)
    ref = b"AGTAACGT"
    leaves = {k: bytes(rng.choice(b"ACGT") for _ in ref) for k in "abcdefghi"}
    a = (("a", "b"), "c"), (("d", "e"), "f"), (("g", "h"), "i")
    b = (("a", "c"), "b"), (("d", "f"), "e"), (("g", "i"), "h")
    source = load_fixture(root / "source.pb", ref, leaves, [tuple(leaves)])
    first = load_fixture(root / "first.pb", ref, leaves, [a])
    # Deliberately reverse the order of the three slots in one donor.
    second = load_fixture(root / "second.pb", ref, leaves, [b[::-1]])
    free = [score_tree(t, leaves, ref)[0] for t in (a, b)]
    mixed = min(
        score_tree(t, leaves, ref)[0]
        for t in itertools.product(*zip(a, b, strict=True))
    )
    # Force just the common root to agree. Enumerate all four labels
    # independently per site, charging the two edges from the reference.
    cost = sum(
        min(
            2 * (base != ref[j])
            + sum(
                score_tree(
                    t, {k: s[j : j + 1] for k, s in leaves.items()}, bytes([base])
                )[0]
                for t in a + b
            )
            for base in b"ACGT"
        )
        for j in range(len(ref))
    )
    require(mixed < min(free) and cost > sum(free), "fixture lacks complementarity")

    def trial(tag, mode, *donors, cap=500_000_000, valid=True, src=source):
        out = root / tag
        args = [
            exe,
            "joint",
            "--source",
            src,
            "--out",
            out,
            "--shared-grammar",
            "--rounds",
            "0",
            "--proof-candidates",
            "0",
            "--proof-work",
            "1",
            "--proof-total-work",
            "1",
            "--proof-preflight",
            "--coordinate-work",
            str(cap),
        ]
        if mode:
            args += ["--coordinate-donors", mode]
        for file in donors:
            args += ["--donor", file]
        invoke(args, root, 3 if valid else 2)
        result = out / "RESULT.json"
        if not valid:
            require(not result.exists(), "failed admission published a summary")
            return None
        h = json.loads(result.read_text())
        events = [
            json.loads(e) for e in (out / "LEDGER.jsonl").read_text().splitlines()
        ]
        (row,) = [e for e in events if e["event"] == "coordinate"]
        require(row["work"] == h["coordinate_work"] <= cap, row)
        require(
            row["shared"] == 1 and row["changes"] == (3 if mode == "complement" else 0),
            row,
        )
        require([row["free0"], row["free1"]] == free, row)
        prices = [check_literal(out / f"donor-{i:06}.pb", h)[0] for i in range(2)]
        require(
            sum(prices) == cost and prices == [row["literal0"], row["literal1"]], prices
        )
        require(h["grammar"]["total"] == mixed and h["lower_bound"] is None, h)
        replay(exe, out, h)
        return row["work"]

    trial("explicit", "shared", first, second)
    used = trial("implicit", "complement", first)
    trial("exact", "complement", first, cap=used)
    trial("short", "complement", first, cap=used - 1, valid=False)
    trial("single", "shared", first, valid=False)
    trial("two", "complement", first, second, valid=False)
    trial("quiet", None, first, valid=False)
    trial("auto", "complement", src=first)
    other = load_fixture(root / "foreign.pb", ref, {**leaves, "i": b"AAAAAAAA"}, [b])
    trial("foreign", "shared", first, other, valid=False)
    dag = load_fixture(root / "dag.pb", ref, leaves, [a, b])
    trial("dag", "shared", first, dag, valid=False)


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as folder:
        run(Path(sys.argv[1]).resolve(), Path(folder))
