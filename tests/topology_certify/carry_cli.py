"""Reprice a checked basis through several insertions on four triangles."""

import sys
import tempfile
from pathlib import Path

from counter_cli import POINTS, VALID, run
from modular_cli import check_rows
from repl import require
from round_cli import triangles
from shape_cli import conflict_triangles
from shell_replay import verify


def check(binary, owner):
    conflict_triangles(binary, owner)
    (owner / "points.txt").write_bytes(VALID)
    (owner / "pool.txt").write_text(triangles()[0])
    start = run(
        binary,
        owner,
        "seed.txt",
        bank_out="base.bank",
        projections=("pool.txt", 12, "all"),
        rounds=0,
    )
    require("carry_work" not in start, start)

    def price(tag, *flags, **kwargs):
        return run(
            binary,
            owner,
            tag + ".txt",
            bank_out=tag + ".bank",
            bank_in="base.bank",
            rounds=0,
            modular=(4, 1),
            points=(*flags, *POINTS),
            **kwargs,
        )

    ordinary = price("ordinary")
    carried = price("continued", "--carry")
    check_rows(owner / "continued.bank", 4)
    require(
        ordinary["lower"] == carried["lower"] == 20
        and carried["solves"] == carried["converged"] == 5
        and carried["carry_restores"] == 4
        and not carried["carry_fallbacks"]
        and carried["carry_basics"] >= 12
        and 0 < carried["carry_work"] < carried["discovery_work"]
        and carried["pivots"] < ordinary["pivots"],
        (ordinary, carried),
    )
    repeat = price("repeat", "--carry", work=carried["work"])
    require(
        carried == repeat
        and (owner / "continued.txt").read_bytes()
        == (owner / "repeat.txt").read_bytes()
        and (owner / "continued.bank").read_bytes()
        == (owner / "repeat.bank").read_bytes(),
        "nondeterministic carried basis",
    )
    (owner / "hint.txt").write_text(
        "BASIS1 12 30 12 14 0 12\n" + "".join(f"B {i + 2} {i}\n" for i in range(12))
    )
    restart = price("restart", "--carry", warm="hint.txt")
    require(
        restart["warm_restarted"]
        and restart["carry_restores"] == 4
        and restart["lower"] == 20,
        restart,
    )
    for mode, flags in (
        ("devex", ("--devex",)),
        ("both", ("--carry", "--devex")),
    ):
        v = price(mode, *flags)
        require(
            v["devex"] == 1
            and ("carry_restores" in v) == (mode == "both")
            and v["lower"] == 20
            and v["converged"] == 5,
            v,
        )
    combined = price("combined", "--carry", "--devex", warm="hint.txt")
    require(
        combined["warm_restarted"]
        and combined["carry_restores"] == 4
        and combined["devex"]
        and combined["lower"] == 20,
        combined,
    )
    price("bad", "--carry", "--carry", invalid=True)
    price("malformed", "--devex", "--devex", invalid=True)
    price("oversized", "--devex", "--pivots", "131073", invalid=True)
    price("zero", "--carry", "--pivots", "0", invalid=True)
    price("short", "--carry", work=carried["work"] - 1, stop="work_limit")
    price("tiny", "--carry", memory=1, stop="memory_limit")
    for path in (owner / "hint.txt", owner / "points.txt", *owner.glob("*.bank")):
        path.unlink()
    result, _ = verify(binary, owner, name="carry-independent", proof="restart.txt")
    require(result["proof_version"] == 5 and result["lower_bound"] == 20, result)


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as work:
        check(Path(sys.argv[1]).resolve(strict=True), Path(work))
