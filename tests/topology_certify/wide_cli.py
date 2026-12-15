"""Generate structural proofs, widen in a fresh process, then replay each frame."""

import os
import random
import subprocess
import sys
import tempfile
from fractions import Fraction
from math import ceil
from pathlib import Path

from repl import bound, check_bracket, receipt, require, score_tree
from shell_replay import certify, invoke, load_fixture, verify

WORK = 2_000_000_000
MEMORY = 256 << 20
MILLIS = 60_000


def widen(
    binary,
    owner,
    target,
    *,
    source="source.pb",
    proof="certify.stdout",
    witness=None,
    width=6,
    groups=20_000,
    rounds=3,
    work=WORK,
    memory=MEMORY,
    stop="none",
    invalid=False,
    unresolved=False,
    preserve=False,
):
    args = [source, proof, target, width, groups, rounds, work, memory, MILLIS]
    if witness:
        args.append(witness)
    path = owner / target
    previous = path.read_bytes() if path.exists() else None
    original = (owner / proof).read_bytes()
    run = subprocess.run(
        [binary, "joint", "--widen", *map(str, args)],
        cwd=owner,
        check=False,
        env=os.environ | {"PATH": str(owner / "empty-path")},
        capture_output=True,
        text=True,
        timeout=90,
    )
    require((owner / proof).read_bytes() == original, "input receipt changed")
    require(not list(owner.glob(target + ".*")), "temporary receipt left behind")
    if invalid or unresolved or preserve or stop != "none":
        require(
            path.read_bytes() == previous
            if previous is not None
            else not path.exists(),
            f"unexpected publication at {path}",
        )
    if invalid:
        require(run.returncode in (1, 2) and "published=1" not in run.stdout, run)
        return
    require(run.returncode == 0 and run.stdout.startswith("widen "), run)
    s = bound["fields"](run.stdout.split()[1:])
    require(s["work"] <= work and s["peak_bytes"] <= memory, s)
    charged = sum(s[k + "_work"] for k in ("intake", "discovery", "replay", "write"))
    require(charged == s["work"] and s["stop"] == stop, s)
    if unresolved or stop != "none":
        require(
            s["status"] == "unresolved" and s["published"] == 0 and "lower" not in s, s
        )
        return s
    if preserve:
        require(
            s["status"] == "verified"
            and s["published"] == 0
            and s["candidate_bytes"] == 0,
            s,
        )
        require(
            s["prior"] == s["lower"] == receipt(original.decode())[0]["lower_bound"], s
        )
        return s
    require(s["status"] == "verified" and s["published"] == 1, s)
    require(
        s["width"] == width and s["group_limit"] == groups and s["rounds"] == rounds, s
    )
    require(s["solves"] and s["selected"] and s["replay_work"], s)
    require(s["write_work"] == s["candidate_bytes"] == path.stat().st_size > 0, s)
    prior, old = receipt(original.decode())
    h, rows = receipt(path.read_text())
    check_bracket(h, prior["work_limit"], prior["bytes_limit"])
    require(
        h["proof_version"] == 5
        and h["hybrid_prior"] == prior.get("hybrid_prior", prior["lower_bound"]),
        h,
    )
    require(h["lower_bound"] == s["lower"] >= s["prior"] == prior["lower_bound"], s)
    for k in (
        "scope",
        "scoring",
        "upper_bound",
        "actual_ua",
        "observations_sha256",
        "reference_sha256",
        "witness_sha256",
    ):
        require(h.get(k) == prior.get(k), k)
    hybrid = rows.pop("topology_certify_hybrid")
    old.pop("topology_certify_hybrid", None)
    require(old == rows, "widening changed the original premises")
    require(
        len(hybrid) == h["hybrid_rows"] > 0
        and [r["ordinal"] for r in hybrid] == list(range(len(hybrid))),
        hybrid,
    )
    packed = Fraction(h["hybrid_numerator"], h["hybrid_denominator"])
    extra = Fraction(h["hybrid_extra_numerator"], h["hybrid_extra_denominator"])
    require(
        h["hybrid_lower"] == ceil(packed + extra)
        and s["lower"] == max(h["hybrid_prior"], h["hybrid_lower"]),
        h,
    )
    v, _ = verify(
        binary,
        owner,
        proof=target,
        name="replay-" + target,
        witness=bool(witness),
        limits=(WORK, MEMORY, MILLIS),
    )
    for k in (
        "proof_version",
        "lower_bound",
        "upper_bound",
        "actual_ua",
        "globally_optimal",
    ):
        require(v[k] == h[k], (k, v))
    return s


def exercise(binary, owner):
    # The same structural triangle used in hybrid_replay, with a second
    # literal on the same named observations to exercise the witness pin.
    rng = random.Random(708)
    ref = b"A" * 16
    leaves = {str(i): bytes(rng.choice(b"AC") for _ in ref) for i in range(18)}
    star = tuple(leaves)
    pairs = tuple(zip(star[::2], star[1::2]))
    load_fixture(owner / "source.pb", ref, leaves, [star])
    load_fixture(owner / "witness.pb", ref, leaves, [pairs])
    load_fixture(owner / "other.pb", ref, {**leaves, "0": b"G" * len(ref)}, [star])
    h, _ = certify(binary, owner)
    require(h["structural_rows"] == 3 and h["lower_bound"] == 59, h)
    first = widen(binary, owner, "wide.txt")
    require(first["lower"] == first["prior"], first)
    for width in (1, 17, 1 << 64):
        widen(binary, owner, "invalid.txt", width=width, invalid=True)
    widen(binary, owner, "invalid.txt", source="other.pb", invalid=True)
    raw = (owner / "wide.txt").read_text()
    for fault in (
        raw.split("topology_certify_end S")[0],
        raw.replace("hybrid_prior=59", "hybrid_prior=60", 1),
        raw.replace(
            "topology_certify_hybrid S ordinal=0",
            "topology_certify_hybrid S ordinal=9",
            1,
        ),
    ):
        require(fault != raw, "failed to alter the receipt")
        (owner / "fault.txt").write_text(fault)
        widen(binary, owner, "invalid.txt", proof="fault.txt", invalid=True)
    # Exhaust the shared budget at each phase, especially after candidate
    # generation and just short of paying for atomic publication.
    before_replay = first["intake_work"] + first["discovery_work"]
    for work in (1, before_replay - 1, before_replay + 1, first["work"] - 1):
        limited = widen(binary, owner, "limited.txt", work=work, stop="work_limit")
        if work > before_replay:
            require(limited["candidate_bytes"] == first["candidate_bytes"], limited)
    widen(binary, owner, "limited.txt", memory=1, stop="memory_limit")
    (owner / "occupied.txt").write_bytes(b"keep this previous proof\n")
    widen(binary, owner, "occupied.txt", invalid=True)
    widen(binary, owner, "certify.stdout", invalid=True)

    h, _ = certify(binary, owner, witness=True)
    require(
        h["witness_pin_available"]
        and h["upper_bound"] == score_tree(pairs, leaves, ref)[0],
        h,
    )
    widen(binary, owner, "literal.txt", witness="witness.pb")
    widen(binary, owner, "missing-witness.txt", unresolved=True)
    widen(binary, owner, "invalid.txt", witness="source.pb", invalid=True)


def strict(binary, owner):
    # Stop discovery early enough to keep the singleton structural bank.
    # This still produces a sealed frame. Verify it with its own fresh meter.
    rng = random.Random(842)
    ref = b"A" * 10
    leaves = {str(i): bytes(rng.choice(b"AC") for _ in ref) for i in range(14)}
    load_fixture(owner / "source.pb", ref, leaves, [tuple(leaves)])
    raw, _ = invoke(
        binary, owner, "certify", "topology_certify(S,20000,67108864,10000)"
    )
    h, _ = receipt(raw)
    v, _ = verify(binary, owner)
    require(h["stop"] == "work_limit" and h["structural_rows"] == 10, h)
    require(v["lower_bound"] == 19 and v["upper_bound"] == 59, v)
    # A weaker proposal on a restricted bank cannot displace the old proof.
    restricted = widen(
        binary, owner, "weaker.txt", width=2, groups=1, rounds=1, preserve=True
    )
    require(restricted["truncated"] and restricted["groups"] == 1, restricted)
    wide = widen(binary, owner, "strong.txt")
    require(wide["lower"] >= 28 and wide["widest"] > 2 and wide["added"] > 0, wide)
    require(wide["cuts"] and wide["dp_complete"], wide)
    frame = (owner / "strong.txt").read_text()
    h, rows = receipt(frame)
    entries = rows["topology_certify_hybrid"]
    require(h["hybrid_prior"] == 19 and any(r["kind"] == "m" for r in entries), h)
    # An equal or stronger v5 restart must recompute every paid term and
    # retain the *unmixed* prior, even after compacting a selected cut.
    again = widen(binary, owner, "restart.txt", proof="strong.txt")
    require(again["seeds"] and again["lower"] >= wide["lower"], again)
    # Overstate the debit of a real incidence row without changing its
    # support. A zero-mass ingredient still requires an independent proof.
    line = next(r for r in frame.splitlines() if " kind=m " in r and " n=0 " in r)
    index = bound["fields"](line.split()[2:])["index"]
    altered = line.replace(f" index={index} ", " index=999 ", 1)
    (owner / "forged.txt").write_text(frame.replace(line, altered, 1))
    widen(binary, owner, "invalid.txt", proof="forged.txt", invalid=True)


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as folder:
        binary = Path(sys.argv[1]).resolve(strict=True)
        for test in (exercise, strict):
            owner = Path(folder) / test.__name__
            owner.mkdir()
            test(binary, owner)
