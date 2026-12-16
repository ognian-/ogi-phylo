"""Directed widening treats integral site points only as discovery hints.

Run with python -B tests/topology_certify/counter_cli.py /path/to/larch3.
"""

import os
import subprocess
import sys
import tempfile
from itertools import combinations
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
    rounds=3,
    bank_in=None,
    bank_out=None,
    projections=None,
    price=None,
    warm=None,
    modular=None,
    separation=None,
    diversity=None,
    converge=False,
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
    args = [source, proof, target, 6, 20_000, rounds, work, memory, MILLIS]
    if witness:
        args.append("witness.pb")
    if bank_out is not None:
        panels = (*panels, "--bank-out", bank_out)
    if bank_in is not None:
        panels = (*panels, "--bank-in", bank_in)
    if projections:
        panels = (*panels, "--projections", *map(str, projections))
    if price is not None:
        panels = (*panels, "--target", *map(str, price))
    if warm is not None:
        panels = (*panels, "--warm", str(warm))
    if modular is not None:
        panels = (*panels, "--modular", *map(str, modular))
    if separation is not None:
        panels = (*panels, "--separate-projections", *map(str, separation))
    if diversity is not None:
        panels = (*panels, "--diversity", *map(str, diversity))
    if converge:
        panels = (*panels, "--converge")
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
    if converge:
        require(s["converge"] == 1 and s["pivot_limit"] == 16384, s)
        require(s["pivots"] <= s["solves"] * s["pivot_limit"], s)
    else:
        require("converge" not in s and "pivot_limit" not in s, s)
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
    written = 0
    if bank_out:
        written = (owner / bank_out).stat().st_size
        require(s["bank_published"] and written == s["bank_bytes"], s)
        if bank_in:
            require(s["bank_loaded"] == (owner / bank_in).stat().st_size, s)
    if s["published"]:
        require(before is None and s["lower"] > s["prior"] and s["replay_work"], s)
        require(s["write_work"] - written == s["candidate_bytes"] == len(after), s)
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
        require(
            before == after and s["lower"] == s["prior"] and s["write_work"] == written,
            s,
        )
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


def replace_point(path, lower):
    """Enumerate new 0/1 supports on this tiny four-triangle example."""
    header, *rows = path.read_text().splitlines()
    tag, *counts = header.split()
    sites, columns, base, n, k = map(int, counts)
    require(tag == "BANK1" and len(rows) == 2 * (n + k), header)
    equations = []
    for line in rows[: n + k]:
        letter, *words = line.split()
        h, d, count, *rest = map(int, words)
        require(letter == "R" and d > 0 and len(rest) == 2 * count, line)
        equations.append((h, list(zip(rest[::2], rest[1::2], strict=True))))
    for support in combinations(range(sites), lower - base):
        x = [int(i in support) for i in range(columns)]
        if all(sum(w * x[i] for i, w in a) >= b for b, a in equations):
            return x
    raise AssertionError("no point on tiny bank")


def checkpoint(binary, owner):
    hints = owner / "points.txt"
    hints.write_bytes(VALID)
    src = "zero.bank"
    s = run(binary, owner, "empty.txt", rounds=0, bank_out=src)
    require(s["lower"] == 16 and not s["published"], s)
    require(s["bank_base"] == 12 and s["bank_columns"] == 30, s)
    start = (owner / src).read_bytes()
    run(binary, owner, "clash.txt", bank_out=src, invalid=True)
    require(start == (owner / src).read_bytes(), "overwrote a bank")
    run(binary, owner, "bad.txt", rounds=0, invalid=True)
    run(binary, owner, "bad.txt", bank_in=src, invalid=True)
    run(binary, owner, "bad.txt", bank_out="bad.txt", invalid=True)
    run(
        binary,
        owner,
        "stop.txt",
        rounds=0,
        bank_out="stop.bank",
        work=s["intake_work"] + 50,
        stop="work_limit",
    )
    require(not (owner / "stop.bank").exists(), "partial bank")

    def write(*points):
        lines = [f"POINTS2 {len(points)} 30"]
        hints.write_text("\n".join(lines + [" ".join(map(str, x)) for x in points]))

    # Identical site coordinates, but one assignment violates a bridge by one.
    live = replace_point(owner / src, 16)
    stale = live.copy()
    stale[12] = 1
    write(stale, live)
    recheck = run(
        binary, owner, "copy.txt", rounds=0, bank_in=src, bank_out="copy.bank"
    )
    require(recheck["point_initial"] == recheck["point_stale"] == 1, recheck)
    require((owner / "copy.bank").read_bytes() == start, "roundtrip mismatch")
    write(*([stale] * 64))
    skip = run(binary, owner, "skip.txt", bank_in=src, bank_out="skip.bank")
    require(
        skip["point_stale"] == 64
        and not skip["point_offers"]
        and skip["solves"] == 1
        and not skip["point_eliminated"],
        skip,
    )

    # Keep a stale sample in every round to check immediate retirement.
    lower = 16
    for i, expected in enumerate((16, 16, 18, 20)):
        target = f"pass-{i}.bank"
        current = replace_point(owner / src, lower)
        write(current, stale)
        r = run(binary, owner, f"pass-{i}.txt", rounds=1, bank_in=src, bank_out=target)
        require(r["point_initial"] == r["point_stale"] == r["point_eliminated"] == 1, r)
        require(not r["point_live"] and r["lower"] == expected, r)
        require(r["point_kept"] == r["point_covered"] == 1, r)
        src, stale, lower = target, current, expected

    # No checkpoint or point bytes appear in a standard verifier invocation.
    saved = (owner / src).read_bytes()
    write(stale)
    r = run(
        binary, owner, "repack.txt", rounds=0, bank_in=src, bank_out="repacked.bank"
    )
    require(r["lower"] == 20 and r["point_stale"] == 1 and r["published"], r)
    require((owner / "repacked.bank").read_bytes() == saved, "resume changed bank")
    direct = run(
        binary,
        owner,
        "converged.txt",
        rounds=0,
        bank_in=src,
        bank_out="recovered.bank",
        converge=True,
    )
    require(direct["lower"] == 20 and direct["pivots"] and direct["converged"], direct)
    require((owner / "recovered.bank").read_bytes() == saved, "recovery changed bank")
    for edited in (
        saved + b"\n",
        saved[:-3],
        saved.replace(b"R 4 ", b"R 5 ", 1),
        saved.replace(b"P 4 4 ", b"P 4 8 ", 1),
        saved.replace(b"K 2 3 ", b"K 2 999 ", 1),
    ):
        require(edited != saved, "empty corruption")
        (owner / "tampered.bank").write_bytes(edited)
        run(
            binary,
            owner,
            "rejected.txt",
            rounds=0,
            bank_in="tampered.bank",
            bank_out="bad-output.bank",
            invalid=True,
        )
        require(not (owner / "bad-output.bank").exists(), "published bad bank")


def projections(binary, owner):
    pool = owner / "projection.txt"
    points = owner / "points.txt"
    header = "PROJECTIONS1 12 4\n"
    q = "Q 4 2 1 0 8 9 10 "
    # Equality, violation, equality and an exact alias.
    valid = header + "".join(
        q + x + "\n" for x in ("7 1 8 1", "8 1 9 1", "7 1 9 1", "7 1 8 1")
    )
    pool.write_text(valid)
    x = [int(i in {1, 2, 4, 6}) for i in range(30)]
    points.write_text("POINTS2 1 30 " + " ".join(map(str, x)))

    def search(tag, mode="combined", limit=2, base="zero.bank", **kwargs):
        previous = pool.read_bytes() if pool.exists() else None
        result = run(
            binary,
            owner,
            tag + ".txt",
            bank_out=tag + ".bank",
            bank_in=base,
            projections=(pool.name, limit, mode),
            converge=True,
            rounds=0,
            **kwargs,
        )
        if previous is not None:
            require(pool.read_bytes() == previous, "changed proposals")
        if kwargs.get("invalid") or kwargs.get("stop"):
            require(not (owner / (tag + ".bank")).exists(), "partial bank")
        return result

    direct = search("direct", "violating")
    both = search("both")
    for s in direct, both:
        require(
            s["proj_bytes"] == len(valid)
            and s["proj_read"] == 4
            and s["proj_unique"] == 3
            and s["proj_violating"] == 1
            and s["proj_tight"] == 2,
            s,
        )
        require(
            s["proj_covered"] == s["point_initial"] == s["point_eliminated"] == 1
            and s["point_live"] == 0
            and s["bank_rows"] == 2 + s["proj_kept"],
            s,
        )
    require(direct["proj_mask"] == 2 and direct["proj_kept_tight"] == 0, direct)
    require(both["proj_mask"] == 3 and both["proj_kept_tight"] == 1, both)
    retained = search("retained", "combined", base="both.bank")
    require(
        retained["proj_unique"] == 1
        and retained["point_stale"] == 1
        and retained["proj_kept"] == 0,
        retained,
    )
    require(
        (owner / "retained.bank").read_bytes() == (owner / "both.bank").read_bytes(),
        "added stale rows",
    )
    force = search("force", "all", base="both.bank")
    require(
        force["proj_unique"] == force["proj_kept"] == 1 and force["proj_mask"] == 4,
        force,
    )
    first = search("first-import", "all", limit=1, base=None)
    require(first["proj_mask"] == 1 and first["point_live"] == 1, first)
    # No selected recommendation, even on a tight point, bypasses checking.
    search("no-mode", "missing", invalid=True)
    for cap in (0, 65537):
        search("no-limit", limit=cap, invalid=True)
    run(
        binary, owner, "bad-target.txt", projections=(pool.name, 1, "all"), invalid=True
    )
    for wrong in (
        "",
        "PROJECTIONS1 12 0",
        "PROJECTIONS1 12 65537",
        valid + "garbage",
        valid[:-3],
        valid.replace("12 4", "13 4"),
        valid.replace("Q 4", "Q 8"),
        valid.replace("0 8 9", "0 8 8"),
        valid.replace("0 8 9", "0 8 7"),
        valid.replace("8 9 10", "8 9 99"),
        valid.replace("7 1 8 1", "7 0 8 1"),
        valid.replace("7 1 8 1", "7 1 7 1"),
        valid.replace("7 1 9 1", "7 1 9 65536"),
        valid.replace("7 1 9 1", "7 1 13 1"),
        # Only the last, unselected, duplicate entry has a forged debit.
        valid[: valid.rindex("Q")]
        + valid[valid.rindex("Q") :].replace("2 1 0", "2 2 0"),
    ):
        pool.write_text(wrong)
        search("tamper", "all", limit=1, invalid=True)
    pool.unlink()
    search("missing", invalid=True)
    pool.write_text(valid.replace("Q 4 2 1", "Q 4 2 0"))
    free = search("automatic")
    require(
        free["proj_mask"] == both["proj_mask"]
        and (owner / "automatic.bank").read_bytes()
        == (owner / "both.bank").read_bytes(),
        free,
    )
    search("limited-import", work=free["intake_work"] + 500, stop="work_limit")
    # Recover all 12 incompatible pairs without their four rounded cuts.
    rows = []
    for line in (owner / "pass-3.bank").read_text().splitlines():
        if line.startswith("P 4 4 6 "):
            parts = line.split()
            rows.append("Q 4 2 1 " + " ".join(parts[5:12:2] + parts[12:]))
    require(len(rows) == 12, "triangle fixture changed")
    pool.write_text("PROJECTIONS1 12 12\n" + "\n".join(rows))
    publication = search("pooled", "all", limit=12)
    require(
        publication["published"]
        and publication["lower"] >= 18
        and publication["proj_kept"] == 12,
        publication,
    )
    targets(binary, owner, search)


def targets(binary, owner, search):
    # All twelve offers are catalogued first. Only the positive support
    # of an exactly checked packing may thin that new projection slice.
    def price(name, n, d=1, **kw):
        return search(name, "all", 12, price=(n, d), **kw)

    full = price("full", 0)
    require(
        full["target_reached"]
        and not full["target_passes"]
        and not full["target_fallback"]
        and full["target_full_n"] == 18 * full["target_full_d"]
        and 0 < full["target_kept"] < full["proj_kept"] == 12
        and full["bank_rows"] == 2 + full["target_kept"]
        and full["pack_n"] == 18 * full["pack_d"]
        and full["published"],
        full,
    )
    sparse = price("fraction", 33, 2)
    require(
        sparse["target_passes"] == sparse["target_solved"] == 2
        and sparse["solves"] == sparse["converged"] == 4
        and sparse["target_reached"]
        and not sparse["target_fallback"]
        and 2 * sparse["pack_n"] >= 33 * sparse["pack_d"],
        sparse,
    )
    missed = price("missed", 19)
    require(
        missed["published"]
        and missed["target_fallback"]
        and not missed["target_reached"]
        and not missed["target_passes"]
        and missed["lower"] == full["lower"],
        missed,
    )
    # A proposal excluded the sample, but is unnecessary for the lower
    # target. Its discarded violation must not retire that assignment.
    low = price("low", 16)
    require(
        low["proj_covered"] == low["point_initial"] == low["point_live"] == 1
        and not low["point_eliminated"]
        and not low["target_kept"]
        and low["target_stage"] == 1
        and (owner / "low.bank").read_bytes() == (owner / "zero.bank").read_bytes(),
        low,
    )
    # On a restart the paid prefix cannot be discarded by new pricing.
    kept = price("kept", 16, base="full.bank")
    require(
        not kept["target_kept"]
        and kept["published"]
        and kept["lower"] == full["lower"]
        and (owner / "kept.bank").read_bytes() == (owner / "full.bank").read_bytes(),
        kept,
    )
    for pair in ((0, 0), (0, 2), (-1, 1), (17, 0), (1, "x"), (2**64, 1)):
        price("bad-price", *pair, invalid=True)
    run(
        binary, owner, "orphan.txt", price=(17, 1), bank_out="orphan.bank", invalid=True
    )
    price("stop-target", 33, 2, work=sparse["discovery_work"] // 2, stop="work_limit")


def check(binary, owner):
    conflict_triangles(binary, owner)
    hints = owner / "points.txt"
    hints.write_bytes(VALID)
    s = run(binary, owner, "directed.txt")
    require(s["point_count"] == 2 and s["point_covered"] == 1, s)
    require(s["point_offers"] >= s["point_hits"] > 0 and s["point_kept"] > 0, s)
    solved = run(binary, owner, "solve.txt", converge=True)
    require(solved["published"] and solved["lower"] == 20, solved)
    for passes, width, starts in (
        (0, 3, 1),
        (33, 3, 1),
        (1, 1, 2),
        (1, 33, 2),
        (2, 4, 0),
        (2, 4, 4097),
    ):
        run(
            binary,
            owner,
            "bad.txt",
            bank_out="bad.bank",
            invalid=True,
            diversity=(passes, width, starts),
        )
    diverse = run(
        binary,
        owner,
        "diverse.txt",
        bank_out="diverse.bank",
        diversity=(2, 3, 12),
    )
    require(
        diverse["published"] and diverse["lower"] == 20 and diverse["diversity_scans"],
        diverse,
    )
    # The premise has no weighted rows. Adding the first projections
    # establishes an empty primary packing worth the singleton floor.
    h, _ = receipt((owner / "diverse.txt").read_text())
    require(h["weight_rows"] > 0 and h["weighted_lower"] == 12, h)
    resumed = run(
        binary,
        owner,
        "loaded.txt",
        bank_in="diverse.bank",
        bank_out="loaded.bank",
        rounds=0,
    )
    require(resumed["lower"] == 20, resumed)
    lines = (owner / "diverse.bank").read_text().splitlines()
    n = sum(map(int, lines[0].split()[-2:]))
    i = next(i for i, line in enumerate(lines) if line.startswith("P 5 "))
    # Forge the row and its recipe consistently. Replay must reject
    # the incorrect genotype count on the actual source.
    for row, field in ((i, 2), (i - n, 1)):
        cells = lines[row].split()
        cells[field] = str(int(cells[field]) + 1)
        lines[row] = " ".join(cells)
    (owner / "false.bank").write_text("\n".join(lines) + "\n")
    run(
        binary,
        owner,
        "false.txt",
        bank_in="false.bank",
        bank_out="out.bank",
        invalid=True,
    )
    run(binary, owner, "halt.txt", converge=True, work=1, stop="work_limit")
    run(
        binary,
        owner,
        "duplicate.txt",
        converge=True,
        panels=("--converge",),
        invalid=True,
    )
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
    checkpoint(binary, owner)
    projections(binary, owner)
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
