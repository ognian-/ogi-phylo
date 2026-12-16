"""Fresh-process C3 + shared-shape replay, including independent Sankoff optima."""

import os
import subprocess
import sys
import tempfile
from fractions import Fraction
from pathlib import Path

from repl import binary_shapes, bound, load_fixture, receipt, require, score_tree
from shell_replay import certify, invoke, verify
from wide_cli import MEMORY, MILLIS, WORK, widen

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "docs/atg"))
from native_hybrid import attach


def replay(binary, owner, name, data, *, witness=False, status="verified", work=WORK):
    proof = name + ".txt"
    (owner / proof).write_text(data)
    v, _ = verify(
        binary,
        owner,
        name="verify-" + name,
        proof=proof,
        witness=witness,
        status=status,
        limits=(work, MEMORY, MILLIS),
    )
    if status == "verified":
        h, _ = receipt(data)
        for key in ("lower_bound", "upper_bound", "globally_optimal"):
            require(h[key] == v[key], (key, v))
    return v


def discovery(
    binary,
    owner,
    target,
    *,
    proof="certify.stdout",
    options=("--panels", 6, 128),
    witness=True,
    work=WORK,
    memory=MEMORY,
    stop="none",
    invalid=False,
    conflicts=False,
    preserve=False,
):
    args = [
        "source.pb",
        proof,
        target,
        6,
        20_000,
        3,
        work,
        memory,
        MILLIS,
        *(["witness.pb"] if witness else []),
        *options,
    ]
    path = owner / target
    previous = path.read_bytes() if path.exists() else None
    original = (owner / proof).read_bytes()
    mode = "--widen-conflicts" if conflicts else "--widen-shapes"
    run = subprocess.run(
        [binary, "joint", mode, *map(str, args)],
        cwd=owner,
        check=False,
        env=os.environ | {"PATH": str(owner / "empty-path")},
        capture_output=True,
        text=True,
        timeout=90,
    )
    require((owner / proof).read_bytes() == original, "input receipt changed")
    require(not list(owner.glob(target + ".*")), "temporary receipt left behind")
    if invalid or preserve or stop != "none":
        require((path.read_bytes() if path.exists() else None) == previous, run)
    if invalid:
        require(run.returncode in (1, 2) and "published=1" not in run.stdout, run)
        return
    require(run.returncode == 0 and run.stdout.startswith("widen "), run)
    s = bound["fields"](run.stdout.split()[1:])
    require(s["work"] <= work and s["peak_bytes"] <= memory and s["stop"] == stop, s)
    charged = sum(s[k + "_work"] for k in ("intake", "discovery", "replay", "write"))
    require(charged == s["work"], s)
    if stop != "none":
        require(
            s["status"] == "unresolved" and not s["published"] and "lower" not in s, s
        )
        return
    if preserve:
        require(s["status"] == "verified" and not s["published"], s)
        require(s["prior"] == s["lower"] == s["best_lower"], s)
        require(s["candidate_bytes"] == s["replay_work"] == s["write_work"] == 0, s)
        return s
    require(s["status"] == "verified" and s["published"] == 1, s)
    if conflicts:
        require(s["prior"] < s["lower"] == s["best_lower"], s)
    require(s["candidate_bytes"] == s["write_work"] == path.stat().st_size, s)
    v, _ = verify(binary, owner, name="check-" + target, proof=target, witness=witness)
    require(v["proof_version"] == 5 and s["prior"] <= v["lower_bound"] == s["lower"], s)
    return s


def optimum(leaves, ref, names):
    return min(
        ((score_tree(tree, leaves, ref)[0], tree) for tree in binary_shapes(names)),
        key=lambda q: q[0],
    )


def disjoint(binary, owner):
    # Three names vary only on sites 1,2. Six others vary only on 3..10.
    # Restricting to either group and the reference cannot increase the
    # group's score. Joining optimal subtrees attains the sum.
    ref = b"A" * 10
    rows = (
        b"ACAAAAAAAA",
        b"CAAAAAAAAA",
        b"CCAAAAAAAA",
        b"AACAACCCCA",
        b"AAACCAACAA",
        b"AAACCACCAA",
        b"AAACAACCCC",
        b"AAACACCAAA",
        b"AACAAAACAC",
    )
    leaves = {str(i): row for i, row in enumerate(rows)}
    names = tuple(leaves)
    a, left = optimum(leaves, ref, names[:3])
    b, right = optimum(leaves, ref, names[3:])
    witness = left, right
    require((a, b) == (3, 14) and score_tree(witness, leaves, ref)[0] == 17, witness)
    # Any one panel of up to seven names must omit a member of at least
    # one group. Every one-name deletion loses at least one unit, even
    # after adding the full singleton costs for omitted states.
    for ranks, best in ((names[:3], a), (names[3:], b)):
        for name in ranks:
            other = tuple(k for k in ranks if k != name)
            projected = optimum(leaves, ref, other)[0]
            outside = sum(
                leaves[name][i] not in {x, *(leaves[k][i] for k in other)}
                for i, x in enumerate(ref)
            )
            require(projected + outside < best, (name, projected, outside))
    load_fixture(owner / "source.pb", ref, leaves, [names])
    load_fixture(owner / "witness.pb", ref, leaves, [witness])
    raw, _ = invoke(
        binary,
        owner,
        "certify",
        "topology_certify(S,W,50000,67108864,10000)",
        witness=True,
    )
    h, rows = receipt(raw)
    require(
        h["distinct_floor"] == 10 and h["lower_bound"] == 16 and h["upper_bound"] == 17,
        h,
    )
    require(
        {r["site"] for r in rows["topology_certify_structural_site"] if r["block"] == 2}
        == {1, 2},
        h,
    )
    control = widen(binary, owner, "control.txt", witness="witness.pb")
    require(control["lower"] == 16, control)
    q = [list(range(3, 9)), [[s, 1] for s in range(3, 11)]]
    bridge = ["b", 2, 1, 1]
    proposal = attach(raw, {"total": 17, "terms": [bridge, ["q", q, 1, 1]]})
    v = replay(binary, owner, "manual", proposal, witness=True)
    require(v["globally_optimal"] and v["lower_bound"] == 17, v)
    low = replay(
        binary,
        owner,
        "low",
        proposal,
        witness=True,
        status="unresolved",
        work=v["work"] - 1,
    )
    require(low["stop"] == "work_limit" and not low["globally_optimal"], low)
    # Both terms demand a unit on sites 1 and 2. The arithmetic sum is
    # correct and even below the prior, but the overlap is impermissible.
    small = [[0, 1, 2, 3], [[1, 1], [2, 1]]]
    overdrawn = attach(raw, {"total": 12, "terms": [bridge, ["q", small, 1, 1]]})
    replay(binary, owner, "overdrawn", overdrawn, witness=True, status="invalid")
    # Two equal half-payments can share the sites. The same primitive
    # can also be retained solely as a zero-mass ingredient of a cut.
    half = attach(raw, {"total": 11, "terms": [["b", 2, 1, 2], ["q", small, 1, 2]]})
    replay(binary, owner, "half", half, witness=True)
    cut = attach(
        raw, {"total": 11, "terms": [["g", [2, [["b", 2, 1], ["q", small, 1]]], 1, 1]]}
    )
    replay(binary, owner, "cut", cut, witness=True)
    invalid = cut.replace("0:0,0:1", "0:0,0:0")
    require(invalid != cut, "zero-mass ingredient missing")
    replay(binary, owner, "bad-cut", invalid, witness=True, status="invalid")
    discovery(binary, owner, "refused.txt", proof="bad-cut.txt", invalid=True)

    result = discovery(binary, owner, "generated.txt")
    require(
        result["shape_panels"]
        and result["shape_candidates"] >= result["shape_added"] > 0,
        result,
    )
    require(2 <= result["shape_widest"] <= 10 and result["lower"] == 17, result)
    require(" kind=q index=6 " in (owner / "generated.txt").read_text(), result)
    # Both halves can cover the 84 possible six-rank choices. Work is
    # shared across shape discovery, triangles, repacking and final replay.
    adaptive = {"conflicts": True, "options": ("--panels", 6, 168)}
    chosen = discovery(binary, owner, "adaptive.txt", **adaptive)
    passes = chosen["solves"] - 1
    require(chosen["lower"] == 17 and chosen["price_vectors"] == 2 * passes, chosen)
    require(
        0 < chosen["shape_panels"] <= 168 * passes and chosen["bundle_rows"], chosen
    )
    discovery(
        binary,
        owner,
        "again-adaptive.txt",
        proof="adaptive.txt",
        conflicts=True,
        preserve=True,
        options=(),
    )
    discovery(
        binary, owner, "bad-adaptive.txt", proof="bad-cut.txt", invalid=True, **adaptive
    )
    discovery(
        binary,
        owner,
        "limited.txt",
        work=chosen["work"] - 1,
        stop="work_limit",
        **adaptive,
    )
    discovery(binary, owner, "limited.txt", memory=1, stop="memory_limit", **adaptive)
    discovery(binary, owner, "adaptive.txt", invalid=True, **adaptive)
    # The legacy mode can reuse and reserialize checked shape rows, even
    # though it generates none. The new mode also restarts from v5.
    restart = widen(
        binary, owner, "again.txt", proof="manual.txt", witness="witness.pb"
    )
    require(restart["lower"] == 17, restart)
    discovery(binary, owner, "mixed.txt", proof="control.txt", options=())
    for options in (
        ("--panels", 3, 1),
        ("--panels", 8, 1),
        ("--panels", 5, 0),
        ("--panels", 5, 1_000_001),
        ("--panels", 5),
    ):
        discovery(binary, owner, "refused.txt", options=options, invalid=True)
    discovery(binary, owner, "generated.txt", invalid=True)
    discovery(binary, owner, "limited.txt", memory=1, stop="memory_limit")
    before = result["intake_work"] + result["discovery_work"]
    for work in (before - 1, before + 1, result["work"] - 1):
        discovery(binary, owner, "limited.txt", work=work, stop="work_limit")


def conflict_triangles(binary, owner):
    # Within each disjoint triplet every two sites cross using the fixed
    # reference. The three pair inequalities imply two extra changes. This
    # literal tree attains five per triplet, hence twenty overall.
    ref = b"A" * 12
    leaves = {
        str(3 * i + j): b"A" * (3 * i) + block + b"A" * (9 - 3 * i)
        for i in range(4)
        for j, block in enumerate((b"CCA", b"CAC", b"ACC"))
    }
    a, b, c, d = [((str(i), str(i + 1)), str(i + 2)) for i in range(0, 12, 3)]
    require(score_tree(((a, b), (c, d)), leaves, ref)[0] == 20, leaves)
    load_fixture(owner / "source.pb", ref, leaves, [tuple(leaves)])
    raw, _ = invoke(
        binary, owner, "certify", "topology_certify(S,26000,67108864,10000)"
    )
    h, _ = receipt(raw)
    require(h["lower_bound"] == 16, h)
    args = {"options": ("--panels", 4, 1), "witness": False}
    require(widen(binary, owner, "control.txt")["lower"] == 16, h)
    require(discovery(binary, owner, "shapes.txt", **args)["lower"] == 16, h)
    adaptive = discovery(binary, owner, "triangles.txt", conflicts=True, **args)
    require(adaptive["lower"] == 20 and adaptive["conflict_triangles"] == 4, adaptive)
    require(adaptive["conflict_pairs"] == 12, adaptive)
    text = (owner / "triangles.txt").read_text()
    _, ledger = receipt(text)
    rows = ledger["topology_certify_hybrid"]
    paid = [r for r in rows if r["kind"] == "g" and r["n"]]
    require(len(paid) >= 3, paid)
    for cut in paid:
        terms = cut["terms"].split(",")
        require(cut["index"] == 2 and len(terms) == 3, cut)
        for term in terms:
            index, multiplier = map(int, term.split(":"))
            row = rows[index]
            require(multiplier == 1 and row["kind"] == "q" and not row["n"], row)
    # This warm restart needs to retain the selected cut ordinals. If the
    # integer endpoint ties, leave even an existing output file untouched.
    again = discovery(
        binary,
        owner,
        "control.txt",
        proof="triangles.txt",
        conflicts=True,
        preserve=True,
        **args,
    )
    require(again["spread_moves"] > 0 and again["lower"] == 20, again)


def omitted_states(binary, owner):
    # Selected ranks 0,2,3,4 see A and C only. Full observations add G
    # and T on each site. A naive max(full singleton, restricted score)
    # would lose the projected excess of one.
    rows = (b"AC", b"GG", b"CA", b"CC", b"AA", b"TT")
    leaves = {str(i): row for i, row in enumerate(rows)}
    ref = b"AA"
    load_fixture(owner / "source.pb", ref, leaves, [tuple(leaves)])
    h, _ = certify(binary, owner, limits=(50_000, MEMORY, MILLIS))
    require(h["distinct_floor"] == 6 and h["structural_rows"] == 2, h)
    require(optimum(leaves, ref, tuple(leaves))[0] == 7, h)
    raw = (owner / "certify.stdout").read_text()
    ranks = [0, 2, 3, 4]
    require(optimum(leaves, ref, tuple(map(str, ranks)))[0] == 3, ranks)
    for a, b in ((1, 1), (3, 2), (65535, 65535)):
        q = [ranks, [[1, a], [2, b]]]
        total = 6 + Fraction(min(a, b), max(a, b))
        proof = attach(raw, {"total": total, "terms": [["q", q, 1, max(a, b)]]})
        replay(binary, owner, f"price-{a}", proof)
    q = [ranks, [[1, 1], [2, 1]]]
    proof = attach(raw, {"total": 7, "terms": [["q", q, 1, 1]]})
    for i, (before, after) in enumerate(
        (
            ("index=4 n=1", "index=3 n=1"),
            ("index=4 n=1", "index=5 n=1"),
            ("index=4 n=1", "index=18446744073709551615 n=1"),
            ("0:2,0:3", "0:3,0:2"),
            ("0:2,0:3", "0:2,0:2"),
            ("0:4,1:1", "0:6,1:1"),
            ("0:0,0:2", "1:0,0:2"),
            ("0:0,0:2", "0:1,0:2"),
            ("1:1,2:1", "1:1,1:1"),
            ("1:1,2:1", "2:1,1:1"),
            ("1:1,2:1", "1:1,3:1"),
            ("1:1,2:1", "1:1"),
            ("1:1,2:1", "0:1,2:1"),
            ("1:1,2:1", "1:0,2:1"),
            ("1:1,2:1", "1:65536,2:1"),
            ("1:1,2:1", "1:2,2:1"),
            ("1:1,2:1", "1:1,2:1,"),
            ("hybrid_numerator=7", "hybrid_numerator=6"),
        )
    ):
        require(proof.count(before) == 1, before)
        replay(
            binary, owner, f"reject-{i}", proof.replace(before, after), status="invalid"
        )


def duplicates(binary, owner):
    # Six distinct nonreference profiles among 18 observations. The first
    # representative is repeated at ranks 2 and 4. A seventh slot can
    # be padded with rank 0 without changing the attainable excess.
    ref = b"AAAAAAAA"
    active = (
        b"CAACCCCA",
        b"ACCAACAA",
        b"ACCACCAA",
        b"ACAACCCC",
        b"ACACCAAA",
        b"CAAAACAC",
    )
    rows = (ref, active[0], active[0], ref, *active, *([ref] * 8))
    leaves = {f"{i:02}": row for i, row in enumerate(rows)}
    load_fixture(owner / "source.pb", ref, leaves, [tuple(leaves)])
    raw, _ = invoke(
        binary, owner, "certify", "topology_certify(S,50000,67108864,10000)"
    )
    require(receipt(raw)[0]["lower_bound"] == 13, raw[:200])
    for n in (6, 7):
        target = f"dup-{n}.txt"
        s = discovery(binary, owner, target, options=("--panels", n, 1), witness=False)
        require(s["lower"] == 14 and s["shape_added"] == 1, s)
        _, rows = receipt((owner / target).read_text())
        (q,) = rows["topology_certify_hybrid"]
        require(q["kind"] == "q" and q["index"] == n, q)
        tips = "0:1,0:5,0:6,0:7,0:8,0:9,"
        require(q["terms"].startswith(("0:0," if n == 7 else "") + tips), q)


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as folder:
        binary = Path(sys.argv[1]).resolve(strict=True)
        for test in (disjoint, omitted_states, duplicates, conflict_triangles):
            owner = Path(folder) / test.__name__
            owner.mkdir()
            test(binary, owner)
