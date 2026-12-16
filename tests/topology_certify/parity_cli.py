"""Parity separation on an odd cycle and four disjoint triangles."""

import subprocess
import sys
import tempfile
from collections import Counter
from pathlib import Path

from counter_cli import POINTS, VALID, run
from modular_cli import check_rows
from repl import bound, load_fixture, require
from round_cli import triangles
from shape_cli import conflict_triangles
from shell_replay import invoke, verify
from wide_cli import MEMORY, MILLIS, WORK


def cycle(binary, owner):
    # At every site, just two consecutive leaves differ from the
    # reference. Any adjacent pair of sites is therefore incompatible.
    # Some of the source's earlier 12-site rows can replace whole runs
    # of pair constraints. The surviving recipe still spans two words.
    n = 81
    leaves = {
        f"x{j:03}": bytes(67 if j in (i, (i + 1) % n) else 65 for i in range(n))
        for j in range(n)
    }
    load_fixture(owner / "source.pb", b"A" * n, leaves, [tuple(leaves)])
    invoke(binary, owner, "certify", "topology_certify(S,400000,67108864,10000)")
    (owner / "points.txt").write_text(f"POINTS1 1 {n} " + "0 " * n)
    lines = [f"PROJECTIONS1 {n} {n}"]
    for i in range(n):
        ranks = " ".join(map(str, sorted((i + j) % n for j in range(4))))
        a, b = sorted((i + 1, (i + 1) % n + 1))
        lines.append(f"Q 4 2 1 {ranks} {a} 1 {b} 1")
    (owner / "cycle.q").write_text("\n".join(lines) + "\n")
    args = [
        "joint",
        "--widen-counter",
        "source.pb",
        "certify.stdout",
        "proof.txt",
        6,
        20000,
        0,
        WORK,
        MEMORY,
        MILLIS,
        "--bank-out",
        "bank.txt",
        "--projections",
        "cycle.q",
        n,
        "all",
        "--parity",
        1,
        1,
        *POINTS,
    ]
    result = subprocess.run(
        [binary, *map(str, args)],
        cwd=owner,
        text=True,
        capture_output=True,
        timeout=60,
        check=True,
    )
    stats = bound["fields"](result.stdout.split()[1:])
    require(
        stats["status"] == "verified"
        and stats["published"]
        and stats["prior"] == 121
        and stats["lower"] == 122,
        stats,
    )
    require(
        stats["parity_added"] == stats["parity_priced"] == 1
        and stats["parity_terms"] > 64,
        stats,
    )
    header, *body = (owner / "bank.txt").read_text().splitlines()
    m = int(header.split()[-2])
    require(len(body) == 2 * (m + 1), "unexpected row count")
    op, den, k, *terms = body[-1].split()
    ids = list(map(int, terms[::2]))
    require(
        op == "K" and den == "2" and int(k) == len(ids) == stats["parity_terms"],
        body[-1],
    )
    require(
        ids == sorted(set(ids))
        and 0 <= ids[0] <= ids[-1] < m
        and terms[1::2] == ["1"] * len(ids),
        body[-1],
    )
    debit = 0
    values = Counter()
    for i in ids:
        rhs, _, count, *coords = map(int, body[i].split()[1:])
        require(2 * count == len(coords), "invalid ingredient")
        debit += rhs
        for j, c in zip(coords[::2], coords[1::2], strict=True):
            values[j] += c
    row = {j: -(-v // 2) for j, v in values.items() if -(-v // 2)}
    rhs, d, count, *coords = map(int, body[m].split()[1:])
    require(
        debit % 2 and rhs == (debit + 1) // 2 and d == 1 and count == len(row),
        "rounded RHS",
    )
    require(row == dict(zip(coords[::2], coords[1::2], strict=True)), "rounded image")
    for path in ("points.txt", "cycle.q", "bank.txt"):
        (owner / path).unlink()
    v, _ = verify(binary, owner, name="check-cycle", proof="proof.txt")
    require(v["proof_version"] == 5 and v["lower_bound"] == 122, v)
    text = (owner / "proof.txt").read_text()
    require("kind=g index=2 n=1 d=1 terms=0:1," in text, "unpaid cut")
    (owner / "bad.txt").write_text(
        text.replace(
            "kind=g index=2 n=1 d=1 terms=0:1,", "kind=g index=2 n=1 d=1 terms=0:2,", 1
        )
    )
    verify(binary, owner, name="bad-cut", proof="bad.txt", status="invalid")


def repeats(binary, owner):
    conflict_triangles(binary, owner)
    (owner / "points.txt").write_bytes(VALID)
    (owner / "tri.q").write_text(triangles()[0])
    before = run(
        binary,
        owner,
        "before.txt",
        projections=("tri.q", 12, "all"),
        rounds=0,
        bank_out="before.bank",
    )
    require("parity_attempts" not in before, before)
    (owner / "points.txt").write_text("POINTS2 1 30 " + "0 " * 30)

    def trial(tag, passes=(4, 1), base="before.bank", **options):
        return run(
            binary,
            owner,
            tag + ".txt",
            bank_in=base,
            bank_out=tag + ".bank",
            points=("--parity", *map(str, passes), *POINTS),
            rounds=0,
            **options,
        )

    sparse = trial("sparse")
    require(
        sparse["solves"] == 5
        and sparse["parity_attempts"] == 4
        and sparse["parity_added"] == 4,
        sparse,
    )
    require(
        sparse["point_stale"] == 1
        and sparse["lower"] == 20
        and sparse["pack_n"] == 20 * sparse["pack_d"],
        sparse,
    )
    check_rows(owner / "sparse.bank", 4)
    require(trial("repeat", work=sparse["work"]) == sparse, "nondeterministic")
    full = trial("full", (16, 200))
    require(full["lower"] == 20 and full["parity_attempts"] < 16, full)
    check_rows(owner / "full.bank", full["parity_added"])
    stable = trial("stable", base="full.bank")
    require(not stable["parity_added"] and stable["solves"] == 1, stable)
    require(
        (owner / "stable.bank").read_bytes() == (owner / "full.bank").read_bytes(),
        "duplicate",
    )
    for limits in ((0, 1), (1, 0), (17, 1), (1, 201), (1,), ("no", 1)):
        trial("bad", limits, invalid=True)
    run(
        binary,
        owner,
        "denied.txt",
        points=("--parity", "1", "1", *POINTS),
        invalid=True,
    )
    trial(
        "budget",
        stop="work_limit",
        work=sparse["intake_work"] + sparse["discovery_work"] - 1,
    )
    trial("memory", stop="memory_limit", memory=1)
    require(
        not (owner / "budget.bank").exists() and not (owner / "memory.bank").exists(),
        "partial checkpoint",
    )


if __name__ == "__main__":
    for check in (cycle, repeats):
        with tempfile.TemporaryDirectory() as work:
            check(Path(sys.argv[1]).resolve(strict=True), Path(work))
