"""Directed widening treats integral site points only as discovery hints.

Run with python -B tests/topology_certify/counter_cli.py /path/to/larch3.
"""

import os
import subprocess
import sys
import tempfile
from pathlib import Path

from repl import bound, receipt, require
from shape_cli import conflict_triangles
from shell_replay import invoke, verify
from wide_cli import MEMORY, MILLIS, WORK

MODE = "--widen-counter"
POINTS = ("--points", "points.txt")
PANELS = ("--panels", "4", "1")
ZERO = b"0 " * 12
MAXIMUM = b"4294967295 " * 12
VALID = b"POINTS1 2\t12\r\n" + ZERO + b"\n" + MAXIMUM


def run(
    binary,
    owner,
    target,
    *,
    proof="certify.stdout",
    source="source.pb",
    points=POINTS,
    panels=PANELS,
    witness=False,
    work=WORK,
    memory=MEMORY,
    invalid=False,
    stop="none",
):
    path = owner / target
    before = path.read_bytes() if path.exists() else None
    originals = {
        p: p.read_bytes()
        for p in (owner / source, owner / proof, owner / "points.txt")
        if p.exists()
    }
    args = [source, proof, target, 6, 20_000, 3, work, memory, MILLIS]
    if witness:
        args.append("witness.pb")
    result = subprocess.run(
        [binary, "joint", MODE, *map(str, args), *panels, *points],
        cwd=owner,
        env=os.environ | {"PATH": str(owner / "empty-path")},
        capture_output=True,
        text=True,
        timeout=90,
        check=False,
    )
    require(all(p.read_bytes() == b for p, b in originals.items()), "input modified")
    require(not list(owner.glob(target + ".*")), "temporary publication")
    after = path.read_bytes() if path.exists() else None
    if invalid:
        require(
            before == after
            and result.returncode == 2
            and "published=1" not in result.stdout,
            result,
        )
        if invalid == "point":
            require("point" in result.stderr.lower(), result)
        return
    require(result.returncode == 0 and result.stdout.startswith("widen "), result)
    s = bound["fields"](result.stdout.split()[1:])
    require(
        s["work"]
        == sum(s[k + "_work"] for k in ("intake", "discovery", "replay", "write"))
        <= work
        and s["peak_bytes"] <= memory,
        s,
    )
    require(s["stop"] == stop, s)
    if stop != "none":
        require(
            s["status"] == "unresolved"
            and not s["published"]
            and "lower" not in s
            and "best_lower" not in s
            and after == before,
            s,
        )
        return s
    h, _ = receipt((owner / proof).read_text())
    require(s["status"] == "verified" and s["prior"] == h["lower_bound"], s)
    # The explicit tree from conflict_triangles attains twenty.
    require(s["prior"] <= s["lower"] == s["best_lower"] <= 20, s)
    require(0 <= s["point_covered"] <= s["point_count"] <= 64, s)
    if s["published"]:
        require(before is None and s["lower"] > s["prior"] and s["replay_work"], s)
        require(s["write_work"] == s["candidate_bytes"] == len(after), s)
        # Verification gets only the observations and proof. Remove the
        # external points to detect any inadvertent dependency on them.
        saved = (owner / "points.txt").read_bytes()
        (owner / "points.txt").unlink()
        try:
            v, _ = verify(
                binary, owner, name="check-" + target, proof=target, witness=witness
            )
            require(v["proof_version"] == 5 and v["lower_bound"] == s["lower"], v)
        finally:
            (owner / "points.txt").write_bytes(saved)
    else:
        require(before == after and s["lower"] == s["prior"] and not s["write_work"], s)
    return s


def malformed(binary, owner):
    path = owner / "points.txt"
    (owner / "existing.txt").write_bytes(b"preserve existing proof")
    for body in (
        b"",
        b"POINTS1",
        b"POINTS2 1 12 " + ZERO,
        b"POINTS1 0 12",
        b"POINTS1 65 12 " + ZERO * 65,
        b"POINTS1 1 11 " + b"0 " * 11,
        b"POINTS1 1 12 " + ZERO[:-2],
        b"POINTS1 1 12 " + ZERO + b"1",
        b"POINTS1 2 12 " + ZERO,
        b"POINTS1 1 12 -1 " + ZERO[2:],
        b"POINTS1 1 12 4294967296 " + ZERO[2:],
        b"POINTS1 1 12 18446744073709551616 " + ZERO[2:],
        VALID + b"\0",
        VALID + b"token",
    ):
        path.write_bytes(body)
        run(binary, owner, "existing.txt", invalid="point")
    path.write_bytes(VALID)
    for args in ((), ("--points",), ("--points", "missing.txt"), POINTS + POINTS):
        run(binary, owner, "refused.txt", points=args, invalid=True)
    # The points cannot bless a false premise or a tampered candidate.
    bad = (owner / "directed.txt").read_text()
    require("hybrid_prior=16 " in bad, "prior missing")
    (owner / "bad.txt").write_text(
        bad.replace("hybrid_prior=16 ", "hybrid_prior=17 ", 1)
    )
    verify(binary, owner, name="reject", proof="bad.txt", status="invalid")
    run(binary, owner, "existing.txt", proof="bad.txt", invalid=True)


def check(binary, owner):
    conflict_triangles(binary, owner)
    hints = owner / "points.txt"
    hints.write_bytes(VALID)
    s = run(binary, owner, "directed.txt")
    require(s["point_count"] == 2 and s["point_covered"] == 1, s)
    require(s["point_offers"] >= s["point_hits"] > 0 and s["point_kept"] > 0, s)
    repeat = run(binary, owner, "again.txt")
    require(s == repeat, "nondeterministic report")
    require(s["published"] and s["lower"] == 20, s)
    require(
        (owner / "directed.txt").read_bytes() == (owner / "again.txt").read_bytes(),
        s,
    )
    run(binary, owner, "directed.txt", invalid=True)
    # An already optimal incident packing cannot improve on its witness.
    run(binary, owner, "control.txt", proof="triangles.txt")
    cutoff = s["intake_work"] + s["discovery_work"]
    for work in {1, cutoff - 1, s["work"] - 1}:
        run(binary, owner, "control.txt", work=work, stop="work_limit")
    run(binary, owner, "limited.txt", memory=1, stop="memory_limit")
    hints.write_bytes(b"POINTS1 64 12 " + MAXIMUM * 64)
    high = run(binary, owner, "all-high.txt", panels=())
    require(
        high["point_count"] == 64
        and high["point_covered"] == 0
        and high["point_hits"] == 0,
        high,
    )
    hints.write_bytes(b"POINTS1 64 12 " + ZERO * 64)
    low = run(binary, owner, "all-low.txt")
    require(low["point_count"] == low["point_covered"] == 64, low)
    malformed(binary, owner)
    (owner / "witness.pb").write_bytes((owner / "source.pb").read_bytes())
    invoke(
        binary,
        owner,
        "paired",
        "topology_certify(S,W,26000,67108864,10000)",
        witness=True,
    )
    run(binary, owner, "paired.txt", proof="paired.stdout", witness=True)


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as work:
        check(Path(sys.argv[1]).resolve(strict=True), Path(work))
