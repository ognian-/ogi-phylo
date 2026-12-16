"""Small independent parity and rejection tests for the slot CLI."""

import argparse
import re
import subprocess
import sys
import tempfile
from pathlib import Path

import numpy as np

from frontier_trials import TESTS, data
from next_slots import slot_signal
from realize_trials import assignment


def check(exe, folder):
    sys.path.insert(0, str(TESTS))
    from repl import encode_source

    def run(label, *paths, expected=None):
        p = subprocess.run(
            [exe, "joint", "--slot-signal", *paths],
            capture_output=True,
            check=False,
            text=True,
            timeout=10,
        )
        answer = re.search(r"slot_signal=(\d+) work=(\d+)", p.stdout)
        if expected is None:
            if answer or not p.returncode:
                raise ValueError((label, p))
            print(label, "rejected")
            return
        if (
            p.returncode
            or not answer
            or int(answer[1]) != expected
            or int(answer[2]) <= 0
        ):
            raise ValueError((label, expected, p))
        print(label, *answer.groups())

    x = data("slot-check")
    ref = x["reference"].encode()
    ua = np.array([b"ACGT".index(n) for n in ref])
    base = ua.copy()
    base[-1] = (base[-1] + 1) % 4
    other = base.copy()
    other[-1] = (other[-1] + 1) % 4

    def write(label, part, bits, top=base, reverse=False, alter=False):
        tree, states, *_ = assignment(x, part, bits, graft=top)
        if alter:
            # Non-root internal labels do not change structural options.
            states[tree[0]] = (states[tree[0]] + 1) % 4
        if reverse:

            def invert(t):
                if isinstance(t, str):
                    return t
                v = tuple(invert(c) for c in reversed(t))
                states[v] = states[t]
                return v

            tree = invert(tree)
        path = folder / label
        encode_source(path, ref, [(tree, {k: v.tolist() for k, v in states.items()})])
        return path

    src = write("src", 0, 0)
    donor = write("donor", 0, 0b11010001)
    action = write("action", 0, 0b10000001)
    cross = write("cross", 1, 0)
    aliased = write("aliased", 0, 0, top=other)
    changed = slot_signal(x, 0, [0, 4, 6, 7])
    left = slot_signal(x, 0, [4, 6])
    full = slot_signal(x, 0, range(8))
    empty = slot_signal(x, 0, [])
    run("changed", src, donor, expected=changed)
    run("action", src, action, donor, expected=left)
    run("order", action, src, action, donor, expected=left)
    run("different_top_genome", src, aliased, expected=full)
    run("different_partition", src, cross, expected=slot_signal(x, 1, range(8)))
    run("different_partition_reversed", cross, src, expected=full)
    run("installed", src, donor, donor, expected=empty)
    run("recombinant", src, action, write("mix", 0, 1), expected=empty)
    run("child_genome", src, write("child", 0, 0, alter=True), expected=empty)
    run("sibling_order", src, write("rev", 0, 209, reverse=True), expected=changed)
    all_codes = {
        slot_signal(x, r, [i for i in range(8) if mask & (1 << i)])
        for r in range(2)
        for mask in range(256)
    }
    if 0 in all_codes or len(all_codes) != 512:
        raise ValueError("collision on pilot partition")
    print("bucket_count", len(all_codes))

    def star(n, file, wrong=False, count=1):
        tree = tuple(f"k{i:02}" for i in range(n))
        states = {k: [0] for k in [tree, *tree]}
        if wrong:
            states[tree[0]] = [1]
        path = folder / file
        encode_source(path, b"A", [(tree, states)] * count)
        return path

    edge = star(64, "edge")
    run(
        "uint64_edge",
        edge,
        edge,
        expected=slot_signal(
            {"leaves": range(64), "groups": [[i] for i in range(64)], "anchors": [[]]},
            0,
            [],
        ),
    )
    run("observation_mismatch", edge, star(64, "different", wrong=True))
    run("dag", edge, star(64, "dag", count=2))
    wide = star(65, "wide")
    run("over_64", wide, wide)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("exe", type=Path)
    opt = cli.parse_args()
    with tempfile.TemporaryDirectory() as d:
        check(opt.exe.resolve(), Path(d))
