"""Small-network price, challenger scheduling, substitution and independent replay."""

import hashlib
import subprocess
import sys
import tempfile
from pathlib import Path

from counter_cli import POINTS, run
from repl import bound, load_fixture, require
from shape_cli import optimum
from shell_replay import invoke, verify
from wide_cli import MEMORY, MILLIS, WORK

WORDS = (b"CCAA", b"CACA", b"ACAC", b"AACC", b"CCCC")


def fixture(binary, owner, alias=False):
    # Six even-weight words including AAAA. A two-contact cover is
    # possible. A connected network needs at least three hidden words.
    # Enumerate binary trees on each of the two disjoint groups.
    ref = b"A" * 8
    leaves = {
        str(5 * i + j): b"A" * (4 * i) + v + b"A" * (4 - 4 * i)
        for i in range(2)
        for j, v in enumerate(WORDS)
    }
    names = tuple(leaves)
    if alias:
        ref += b"G"
        leaves = {k: v + (b"G" if v[0] == 65 else b"T") for k, v in leaves.items()}
    else:
        require(
            [optimum(leaves, ref, group)[0] for group in (names[:5], names[5:])]
            == [8, 8],
            "projection optimum",
        )
    load_fixture(owner / "source.pb", ref, leaves, [names])
    units = 12000 if alias else 18000
    invoke(binary, owner, "certify", f"topology_certify(S,{units},67108864,10000)")
    (owner / "points.txt").write_text(f"POINTS1 1 {len(ref)} " + "1 " * len(ref))
    run(binary, owner, "base.txt", rounds=0, bank_out="base.bank")
    return (owner / "base.bank").read_text().splitlines()


def checkpoint(base, a, b):
    header, r1, r2, p1, p2 = base
    require(header == "BANK1 8 22 8 2 0", header)
    x, y = {5: 1, 6: 3, 7: 4}[a], {5: 1, 6: 3, 7: 4}[b]
    # The cut keeps both source ordinals and its multiplier recipe.
    return "\n".join(
        [
            "BANK1 8 22 8 4 1",
            r1,
            r2,
            f"R {x} 1 4 0 1 1 1 2 1 3 1",
            f"R {y} 1 4 4 1 5 1 6 1 7 1",
            f"R {(x + y + 2) // 3} 1 8 0 1 1 1 2 1 3 1 4 1 5 1 6 1 7 1",
            p1,
            p2,
            f"P {a} {x} 4 1 1 2 1 3 1 4 1",
            f"P {b} {y} 4 5 1 6 1 7 1 8 1",
            "K 3 2 2 1 3 1",
            "",
        ]
    )


def test_networks(binary, owner):
    base = fixture(binary, owner)
    seed = checkpoint(base, 5, 5)
    (owner / "seed.bank").write_text(seed)
    # The first two vectors are tight on the second panel. The third
    # vector is already excluded by the original bank.
    point = [1] * 7 + [0] * 15 + [1] * 6 + [0, 1] + [0] * 14 + [0] * 22
    (owner / "points.txt").write_text("POINTS2 3 22 " + " ".join(map(str, point)))

    def trial(tag, options, source="seed.bank", **kwargs):
        return run(
            binary,
            owner,
            tag + ".proof",
            rounds=0,
            bank_in=source,
            bank_out=tag + ".bank",
            points=(*options, *POINTS),
            **kwargs,
        )

    options = ("--connectors", "--networks", "4", "2", "1000000")
    cheap = trial("cheap", ("--connectors",))
    weak = checkpoint(base, 6, 6)
    require(
        cheap["lower"] == 14
        and cheap["connector_cuts"] == 1
        and (owner / "cheap.bank").read_text() == weak,
        cheap,
    )

    one = trial("one", (*options[:3], "1", "1000000"), source="cheap.bank")
    require(
        one["network_probes"] == one["network_raised"] == 1
        and one["network_eligible"] == 2
        and one["network_hits"] == one["network_missed"] == 2
        and one["network_mask"] == 3
        and one["lower"] == 15
        and (owner / "one.bank").read_text() == checkpoint(base, 6, 7),
        one,
    )
    both = trial("both", options)
    strong = checkpoint(base, 7, 7)
    require(
        both["network_probes"] == both["network_raised"] == both["network_extra"] == 2
        and both["network_cuts"] == both["connector_cuts"] == 1
        and both["point_stale"] == 3
        and both["lower"] == 16
        and (owner / "both.bank").read_text() == strong,
        both,
    )
    require(
        0 < both["network_probe_work"] < both["network_work"] < both["discovery_work"],
        both,
    )
    for tag, flags in (("read", ()), ("again", options)):
        again = trial(tag, flags, source="both.bank")
        require(
            again["lower"] == 16 and (owner / (tag + ".bank")).read_text() == strong,
            again,
        )
    tiny = trial("tiny", (*options[:-1], "8"))
    require(
        tiny["network_stops"] == 2
        and tiny["network_probe_work"] <= 16
        and not tiny["network_raised"]
        and (owner / "tiny.bank").read_text() == weak,
        tiny,
    )
    narrow = trial("narrow", (*options[:2], "3", "1000000", "900000"))
    require(not narrow["network_eligible"] and narrow["lower"] == 14, narrow)
    trial(
        "stop",
        options,
        work=both["intake_work"] + cheap["discovery_work"] + 5000,
        stop="work_limit",
    )
    require(not (owner / "stop.bank").exists(), "published on global exhaustion")
    # Forged coefficients and recipes agree with one another. Only
    # reconstructing the score on the observed genotypes rejects them.
    for debit in (3, 5, 18446744073709551615):
        bad = strong.replace("P 7 4 4 1", f"P 7 {debit} 4 1").replace(
            "R 4 1 4 0", f"R {debit} 1 4 0"
        )
        (owner / "bad.bank").write_text(bad)
        trial("forge", (), source="bad.bank", invalid=True)
    for width, limit, units in (
        (1, 1, 1),
        (33, 1, 1),
        (4, 0, 1),
        (4, 1000001, 1),
        (4, 1, 0),
    ):
        trial("badflag", (*options[:2], *map(str, (width, limit, units))), invalid=True)
    trial("missing", options[1:], invalid=True)
    trial("repeat", (*options, *options[1:]), invalid=True)
    # Authenticate the old index first. Recovery must see the increased
    # debit on the second panel before retiring either assignment.
    pin = hashlib.sha256(seed.encode()).hexdigest()
    (owner / "seed.idx").write_text(f"ACTIVE1 {pin} 5 2\nA 0\nA 1\n")
    args = [
        binary,
        "joint",
        "--widen-counter",
        "source.pb",
        "certify.stdout",
        "active.proof",
        6,
        20000,
        0,
        WORK,
        MEMORY,
        MILLIS,
        "--bank-out",
        "active.bank",
        "--bank-in",
        "seed.bank",
        *options,
        "--compact-out",
        "new.idx",
        "--compact-in",
        "seed.idx",
        *POINTS,
    ]
    proc = subprocess.run(
        list(map(str, args)),
        cwd=owner,
        timeout=60,
        capture_output=True,
        text=True,
        check=True,
    )
    stats = bound["fields"](proc.stdout.split()[1:])
    require(
        stats["compact_exact"] == 1
        and stats["compact_hits"] == 2
        and stats["network_mask"] == 3,
        stats,
    )
    require(
        (owner / "new.idx").read_text().split()[1]
        == hashlib.sha256(strong.encode()).hexdigest(),
        stats,
    )
    for p in (owner / "points.txt", *owner.glob("*.bank"), *owner.glob("*.idx")):
        p.unlink()
    proof = (owner / "both.proof").read_text()
    require(
        proof.count("kind=w index=") == 2
        and proof.count("count=4 kind=0 left=0 right=0 witness=0 numerator=4") == 2,
        "weighted proof",
    )
    replay, _ = verify(binary, owner, name="detached", proof="both.proof")
    require(replay["lower_bound"] == 16 and replay["proof_version"] == 5, replay)
    (owner / "false.proof").write_text(
        proof.replace("witness=0 numerator=4", "witness=0 numerator=5", 1)
    )
    verify(binary, owner, name="reject", proof="false.proof", status="invalid")


def test_equiv(binary, owner):
    header, *body = fixture(binary, owner, alias=True)
    require(header == "BANK1 9 27 9 24 0", header)
    seed = [
        "BANK1 9 27 9 25 0",
        *body[:24],
        "R 4 1 4 0 1 1 1 2 1 3 1",
        *body[24:],
        "P 7 4 4 1 1 2 1 3 1 4 1",
        "",
    ]
    (owner / "seed.bank").write_text("\n".join(seed))

    def trial(tag, limit, source="seed.bank", **kwargs):
        return run(
            binary,
            owner,
            tag + ".proof",
            rounds=0,
            bank_in=source,
            bank_out=tag + ".bank",
            points=("--equiv", str(limit), *POINTS),
            **kwargs,
        )

    trial("sites", 2, invalid=True)
    (owner / "points.txt").write_text("POINTS2 1 27 " + "1 " * 8 + "0 " * 19)
    for limit in (0, 65537):
        trial("badflag", limit, invalid=True)
    result = trial("one", 1)
    require(
        result["point_initial"] == result["point_eliminated"] == 1
        and not result["point_live"]
        and result["equiv_patterns"] == 8
        and result["equiv_kept"] == 1
        and result["equiv_work"] > 0,
        result,
    )
    require(
        (owner / "one.bank").read_text().endswith("P 7 4 4 2 1 3 1 4 1 9 1\n"), result
    )
    stale = trial("again", 65536, "one.bank")
    require(stale["point_stale"] == 1 and not stale["equiv_kept"], stale)
    (owner / "points.txt").write_text("POINTS2 1 27 " + "1 " * 9 + "0 " * 18)
    tie = trial("tie", 2)
    require(
        tie["point_live"] == 1 and tie["equiv_scans"] == 1 and not tie["equiv_offered"],
        tie,
    )


if __name__ == "__main__":
    for check in (test_networks, test_equiv):
        with tempfile.TemporaryDirectory() as work:
            check(Path(sys.argv[1]).resolve(strict=True), Path(work))
