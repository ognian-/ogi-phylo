"""Refit after sparse modular separation, including when every hint is stale."""

import sys
import tempfile
from pathlib import Path

from counter_cli import POINTS, VALID, run
from repl import require
from round_cli import triangles
from shape_cli import conflict_triangles
from shell_replay import verify


def check_rows(path, expected):
    header, *lines = path.read_text().splitlines()
    tag, *parts = header.split()
    sites, columns, base, n, k = map(int, parts)
    require(
        tag == "BANK1" and (sites, columns, base, n, k) == (12, 30, 12, 14, expected),
        header,
    )
    require(len(lines) == 2 * (n + k), "invalid bank size")
    rows = []
    for line in lines[: n + k]:
        tag, *words = line.split()
        rhs, divisor, count, *rest = map(int, words)
        require(tag == "R" and len(rest) == 2 * count and divisor == 1, line)
        row = dict(zip(rest[::2], rest[1::2], strict=True))
        require(len(row) == count, "duplicate coordinate")
        rows.append((row, rhs))
    for j, line in enumerate(lines[n + k + n :]):
        tag, *words = line.split()
        d, count, *rest = map(int, words)
        require(
            tag == "K"
            and d in (2, 3, 5, 7)
            and len(rest) == 2 * count
            and 1 <= count <= 48,
            line,
        )
        indices = rest[::2]
        require(
            indices == sorted(set(indices)) and 0 <= indices[0] <= indices[-1] < n, line
        )
        acc = dict.fromkeys(range(columns), 0)
        rhs = 0
        for i, multiplier in zip(indices, rest[1::2], strict=True):
            require(0 < multiplier < d, line)
            a, b = rows[i]
            rhs += multiplier * b
            for s, v in a.items():
                acc[s] += multiplier * v
        image = {s: -(-v // d) for s, v in acc.items() if -(-v // d)}, -(-rhs // d)
        require(
            image == rows[n + j] and image not in rows[: n + j],
            "incorrect or redundant cut",
        )


def check(binary, owner):
    conflict_triangles(binary, owner)
    (owner / "points.txt").write_bytes(VALID)
    pool = owner / "triangles.q"
    pool.write_text(triangles()[0])
    projections = (pool.name, 12, "all")
    baseline = run(
        binary,
        owner,
        "start.txt",
        bank_out="start.bank",
        projections=projections,
        rounds=0,
    )
    require("mod_added" not in baseline and baseline["lower"] < 20, baseline)
    check_rows(owner / "start.bank", 0)
    # No ordinary discovery rounds, and a hint contradicted on intake.
    (owner / "points.txt").write_text("POINTS2 1 30 " + "0 " * 30)

    def trial(tag, limits=(4, 1), base="start.bank", **kwargs):
        result = run(
            binary,
            owner,
            tag + ".txt",
            bank_out=tag + ".bank",
            bank_in=base,
            modular=limits,
            rounds=0,
            **kwargs,
        )
        if kwargs.get("invalid") or kwargs.get("stop"):
            require(not (owner / (tag + ".bank")).exists(), "partial checkpoint")
            return result
        passes, limit = limits
        require(result["mod_passes"] == passes and result["mod_limit"] == limit, result)
        require(
            0 < result["mod_attempts"] <= passes and result["solves"] <= 1 + passes,
            result,
        )
        require(
            result["mod_priced"] >= result["mod_candidates"] >= result["mod_added"],
            result,
        )
        require(
            result["mod_added"] <= limit * result["mod_attempts"]
            and result["mod_terms"] >= result["mod_added"],
            result,
        )
        return result

    first = trial("one", (1, 1))
    require(
        first["point_stale"] == 1
        and first["point_live"] == 0
        and first["mod_added"] == 1
        and first["mod_candidates"] > 1
        and first["solves"] == 2,
        first,
    )
    check_rows(owner / "one.bank", 1)
    sparse = trial("sparse")
    require(
        sparse["solves"] == 5
        and sparse["mod_added"] == 4
        and sparse["cuts"] == 4
        and sparse["lower"] == 20,
        sparse,
    )
    check_rows(owner / "sparse.bank", 4)
    repeat = trial("repeat", work=sparse["work"])
    require(
        sparse == repeat
        and (owner / "repeat.bank").read_bytes()
        == (owner / "sparse.bank").read_bytes(),
        "not deterministic",
    )
    full = trial("full", (16, 200), base=None, projections=projections, converge=True)
    require(
        full["lower"] == 20 and full["mod_added"] >= 4 and full["mod_attempts"] < 16,
        full,
    )
    check_rows(owner / "full.bank", full["mod_added"])
    stable = trial("stable", base="full.bank")
    require(
        stable["mod_added"] == 0 and stable["solves"] == 1 and stable["lower"] == 20,
        stable,
    )
    require(
        (owner / "stable.bank").read_bytes() == (owner / "full.bank").read_bytes(),
        "duplicate rediscovery",
    )
    for limits in ((0, 1), (17, 1), (1, 0), (1, 201), (1,), ("no", 2)):
        trial("bad", limits=limits, invalid=True)
    trial("bad", points=("--modular", "1", "1", *POINTS), invalid=True)
    run(binary, owner, "no-bank.txt", modular=(1, 1), invalid=True)
    trial(
        "early",
        work=first["intake_work"] + first["discovery_work"] - 1,
        stop="work_limit",
    )
    trial("memory", memory=1, stop="memory_limit")
    for p in (owner / "points.txt", pool, *owner.glob("*.bank")):
        p.unlink()
    v, _ = verify(binary, owner, name="check-sparse", proof="sparse.txt")
    require(v["proof_version"] == 5 and v["lower_bound"] == 20, v)


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as work:
        check(Path(sys.argv[1]).resolve(strict=True), Path(work))
