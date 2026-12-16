"""Checked rounded proposals, cut-on-cut refusal and v5-only replay."""

import sys
import tempfile
from itertools import combinations
from pathlib import Path

from counter_cli import POINTS, VALID, run
from repl import require
from shape_cli import conflict_triangles
from shell_replay import verify

ROUNDED = ("--rounded", "round.txt", *POINTS)


def triangles():
    """Name all twelve conflicts on the four independent triples."""
    result = ["PROJECTIONS1 12 12"]
    cuts = ["ROUNDED1 12 30 12 14 4"]
    for i, ranks in enumerate(("1 2 4", "5 6 7", "8 9 10", "2 3 11")):
        j = i * 3
        for a, b in combinations(range(j + 1, j + 4), 2):
            result.append(f"Q 4 2 1 0 {ranks} {a} 1 {b} 1")
        cuts.append(f"K 2 3 {j + 2} 1 {j + 3} 1 {j + 4} 1")
        cuts.append(f"R 2 1 3 {j} 1 {j + 1} 1 {j + 2} 1")
    return "\n".join(result), "\n".join(cuts)


def check(binary, owner):
    conflict_triangles(binary, owner)
    (owner / "points.txt").write_bytes(VALID)
    q, valid = triangles()
    pool = owner / "projection.txt"
    pool.write_text(q)
    path = owner / "round.txt"
    path.write_text(valid)
    projections = (pool.name, 12, "all")
    baseline = run(
        binary,
        owner,
        "pairs.txt",
        bank_out="pairs.bank",
        rounds=0,
        projections=projections,
    )
    require(baseline["lower"] < 20 and baseline["proj_kept"] == 12, baseline)

    def attempt(tag, *, base="pairs.bank", points=ROUNDED, **kwargs):
        before = path.read_bytes() if path.exists() else None
        result = run(
            binary,
            owner,
            tag + ".txt",
            bank_out=tag + ".bank",
            bank_in=base,
            points=points,
            rounds=0,
            **kwargs,
        )
        if before is not None:
            require(before == path.read_bytes(), "changed proposal")
        if kwargs.get("invalid") or (
            kwargs.get("stop") and not result.get("bank_published")
        ):
            require(not (owner / (tag + ".bank")).exists(), "partial bank")
        return result

    # Post-projection ordinals and checkpoint ordinals must agree.
    s = attempt("cut")
    require(
        s["round_read"] == 4
        and s["round_terms"] == 12
        and s["round_bytes"] == len(valid)
        and s["bank_rows"] == 18
        and s["lower"] == 20
        and s["published"],
        s,
    )
    joint = attempt("both", base=None, projections=projections)
    require(joint["lower"] == 20 and joint["round_read"] == 4, joint)
    attempt("copy", base="cut.bank", points=POINTS)
    for name in ("copy", "both"):
        for suffix in (".bank", ".txt"):
            require(
                (owner / (name + suffix)).read_bytes()
                == (owner / ("cut" + suffix)).read_bytes(),
                "divergent rounded continuation",
            )

    # The existing two bridges have negative occurrence coefficients.
    # After division by two all -1/2 entries must disappear, including
    # negatives on columns unused by the proposed conflict rows.
    bridge = (
        "ROUNDED1 12 30 12 14 1\nK 2 1 0 1\nR 2 1 8 1 1 2 1 4 1 5 1 6 1 8 1 9 1 11 1"
    )
    path.write_text(bridge)
    accepted = attempt("bridge")
    require(accepted["round_read"] == accepted["round_terms"] == 1, accepted)
    for broken in (
        "",
        valid + "\x00",
        valid + " token",
        valid[:-1],
        valid.replace("ROUNDED1", "ROUNDED2"),
        valid.replace("12 30", "13 30"),
        valid.replace("12 30", "12 31"),
        valid.replace("30 12", "30 11"),
        valid.replace("14 4", "13 4"),
        valid.replace("14 4", "14 65537"),
        valid.replace("14 4", "14 0"),
        valid.replace("K 2", "K 1"),
        valid.replace("K 2", "K 18446744073709551616"),
        valid.replace("K 2 3", "K 2 0"),
        valid.replace("2 1 3 1", "2 1 2 1", 1),
        valid.replace("2 1 3 1", "3 1 2 1", 1),
        valid.replace("2 1 3 1", "2 0 3 1", 1),
        valid.replace("2 1 3 1", "2 2 3 1", 1),
        valid.replace("R 2", "R 3", 1),
        valid.replace("R 2 1", "R 2 2", 1),
        valid.replace("R 2 1 3", "R 2 1 4", 1),
        valid.replace("R 2 1 3 0", "R 2 1 3 1", 1),
        valid[:-1] + "2",
        bridge.replace("11 1", "11 -1"),
        bridge.replace("R 2 1 8", "R 2 1 9") + " 12 -1",
    ):
        require(broken != valid, "empty mutation")
        path.write_text(broken)
        attempt("bad", invalid=True)
    # Even though this gives a valid arithmetic image, an old rounded row
    # is not an allowed ingredient. The v5 verifier requires flat recipes.
    path.write_text("ROUNDED1 12 30 12 14 1 K 2 1 14 1 R 1 1 3 0 1 1 1 2 1")
    attempt("nested", base="cut.bank", invalid=True)
    path.unlink()
    attempt("missing", invalid=True)
    with path.open("wb") as stream:
        stream.truncate((64 << 20) + 1)
    attempt("oversized", invalid=True)
    path.write_text(valid)
    attempt("duplicate", points=ROUNDED[:2] + ROUNDED, invalid=True)
    run(binary, owner, "no-bank.txt", points=ROUNDED, invalid=True)
    attempt("repeat", work=s["work"])
    attempt("limited", work=s["work"] - 1, stop="work_limit")
    limited = owner / "limited.bank"
    if limited.exists():
        require(
            limited.read_bytes() == (owner / "cut.bank").read_bytes(),
            "partial checkpoint",
        )
    attempt("early", work=s["intake_work"] + 10, stop="work_limit")
    attempt("memory", memory=1, stop="memory_limit")
    # Replay with only the source and published receipt.
    for p in (path, pool, owner / "points.txt", *owner.glob("*.bank")):
        p.unlink()
    v, _ = verify(binary, owner, name="independent", proof="cut.txt")
    require(v["proof_version"] == 5 and v["lower_bound"] == 20, v)


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as work:
        check(Path(sys.argv[1]).resolve(strict=True), Path(work))
