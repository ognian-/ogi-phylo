"""Checked exact basis and rational restarts on four disjoint triangles."""

import sys
import tempfile
from pathlib import Path

from counter_cli import VALID, run
from repl import require
from round_cli import ROUNDED, triangles
from shape_cli import conflict_triangles
from shell_replay import verify


def check(binary, owner):
    conflict_triangles(binary, owner)
    (owner / "points.txt").write_bytes(VALID)
    pool, cuts = triangles()
    (owner / "pool.txt").write_text(pool)
    (owner / "round.txt").write_text(cuts)
    run(
        binary,
        owner,
        "seed.txt",
        rounds=0,
        projections=("pool.txt", 12, "all"),
        bank_out="pairs.bank",
    )
    warm = owner / "warm.txt"

    def price(tag, text, base="pairs.bank", **kw):
        if text is not None:
            warm.write_text(text)
        result = run(
            binary,
            owner,
            tag + ".txt",
            rounds=0,
            warm=warm.name,
            bank_in=base,
            bank_out=tag + ".bank",
            **kw,
        )
        if text is not None:
            require(warm.read_text() == text, "restart file modified")
        if kw.get("invalid") or (kw.get("stop") and not result.get("bank_published")):
            require(not (owner / (tag + ".bank")).exists(), "invalid bank published")
        return result

    # Each three-pair block has solution (1/2,1/2,1/2). Specify just the
    # row and tight-column sets, and check the exact recovery of all masses.
    basis = "BASIS1 12 30 12 14 0 12\n" + "".join(f"B {i + 2} {i}\n" for i in range(12))
    direct = "WARM1 12 30 12 14 0 12\n" + "".join(f"M {i + 2} 1 2\n" for i in range(12))
    for raw, exact, tag in ((basis, 1, "basis"), (direct, 0, "direct")):
        v = price(tag, raw)
        require(
            v["warm_used"]
            and v["warm_n"] == 18 * v["warm_d"]
            and v["warm_count"] == 12
            and v["warm_basis"] == v["warm_restarted"] == exact
            and v["warm_bytes"] == len(raw)
            and v["warm_pivots"] == 12 * exact
            and v["lower"] == 20,
            v,
        )
        require(
            (owner / (tag + ".bank")).read_bytes()
            == (owner / "pairs.bank").read_bytes(),
            "changed bank",
        )
    # The rounded rows follow all fourteen primitives. Every binding
    # column has coefficient one, and its own discovered cycle has debit 2.
    rounded = "BASIS1 12 30 12 14 4 4\n" + "".join(
        f"B {i + 14} {3 * i}\n" for i in range(4)
    )
    both = price(
        "both",
        rounded,
        points=("--rounded", "round.txt", "--warm", warm.name, *ROUNDED[2:]),
        invalid=True,
    )
    require(both is None, "duplicate option accepted")
    run(
        binary,
        owner,
        "rounds.txt",
        rounds=0,
        bank_in="pairs.bank",
        bank_out="cut.bank",
        points=ROUNDED,
    )
    v = price("cuts", rounded, base="cut.bank", converge=True)
    require(
        v["warm_restarted"] and v["warm_n"] == 20 * v["warm_d"] and v["lower"] == 20, v
    )
    together = run(
        binary,
        owner,
        "together.txt",
        bank_out="together.bank",
        projections=("pool.txt", 12, "all"),
        points=(*ROUNDED[:2], "--warm", warm.name, *ROUNDED[2:]),
        rounds=0,
    )
    require(
        together["round_read"] == 4
        and together["warm_restarted"]
        and together["lower"] == 20
        and (owner / "together.bank").read_bytes() == (owner / "cut.bank").read_bytes(),
        together,
    )
    # The first primitive has zero mass in the square system. Keep
    # its basic position for pricing and emit just the four paid cuts.
    degenerate = "BASIS1 12 30 12 14 4 5 B 2 0 B 14 2 B 15 3 B 16 6 B 17 9"
    restored = price("degenerate", degenerate, base="cut.bank")
    require(
        restored["warm_pivots"] == restored["warm_count"] == 5
        and restored["warm_restarted"]
        and restored["warm_n"] == 20 * restored["warm_d"]
        and restored["selected"] == 4
        and restored["lower"] == 20,
        restored,
    )
    for wrong in (
        "",
        basis + "garbage",
        basis[:-3],
        basis.replace("BASIS1", "BASIS2"),
        basis.replace("12 30", "13 30"),
        basis.replace("30 12", "31 12"),
        basis.replace("12 14", "11 14"),
        basis.replace("14 0", "13 0"),
        basis.replace("0 12\n", "1 12\n"),
        basis.replace("0 12\n", "0 0\n"),
        basis.replace("B 3 1", "B 2 1"),
        basis.replace("B 3 1", "B 3 0"),
        basis.replace("B 13 11", "B 14 11"),
        basis.replace("B 13 11", "B 13 30"),
        basis.replace("B 13 11", "B 13 12"),  # singular basis
        "BASIS1 12 30 12 14 0 1 B 0 12",  # only a zero mass
        "BASIS1 12 30 12 14 0 2 B 2 0 B 4 2",  # simultaneous overload on column 1
        direct.replace("M 2 1 2", "M 2 2 2"),
        direct.replace("M 2 1 2", "M 2 0 2"),
        direct.replace("M 2 1 2", "M 2 1 0"),
        direct.replace("M 2 1 2", "M 2 1 18446744073709551616"),
        direct.replace("M 2 1 2", "M 2 1 18446744073709551615"),
        direct.replace("M 3 1 2", "M 2 1 2"),
        rounded,  # mismatched cut count
    ):
        price("bad", wrong, invalid=True)
    warm.unlink()
    price("missing", None, invalid=True)
    with warm.open("wb") as stream:
        stream.truncate((64 << 20) + 1)
    price("huge", None, invalid=True)
    run(binary, owner, "orphan.txt", warm=warm.name, invalid=True)
    price(
        "limited",
        rounded,
        base="cut.bank",
        converge=True,
        work=v["work"] - 1,
        stop="work_limit",
    )
    price("memory", basis, memory=1, stop="memory_limit")
    for p in (
        warm,
        owner / "points.txt",
        owner / "round.txt",
        owner / "pool.txt",
        *owner.glob("*.bank"),
    ):
        p.unlink()
    v, _ = verify(binary, owner, name="restart-independent", proof="cuts.txt")
    require(v["proof_version"] == 5 and v["lower_bound"] == 20, v)


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as work:
        check(Path(sys.argv[1]).resolve(strict=True), Path(work))
