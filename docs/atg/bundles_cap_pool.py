"""Reconstruct the last d10 pool in original coordinates, including its 250 cuts."""

import json
from pathlib import Path
from types import SimpleNamespace

import construct_records_bank as banks
import numpy as np
from active_parity_project import incidence
from active_parity_survivor import strengthen
from foundry_face import Game, digest, require
from foundry_parity import load
from foundry_parity_round import round_pairs
from scipy.sparse import vstack

FOUND = "atg-foundry.uqqJNBeF"
CASES = ("d1", "d3", "d4", "d7", "d10", "pooled", "late", "fresh")


def pooled(archive):
    work = archive / FOUND / "parity"
    a = SimpleNamespace(
        results=archive, work=work, binary=archive / FOUND / "release/latest/bin/larch3"
    )
    require((work / "step1.npy").is_file(), "missing price archive")
    s, d = load(a, "join")
    strengthen(s)
    extras = json.loads((work / "join-round.json").read_text())
    original = len(s.B)
    matrix, rhs = round_pairs(s.A, s.B, incidence(extras, original))
    s.A = vstack([s.A, matrix], format="csr")
    s.B = np.r_[s.B, rhs]
    full = np.load(work / "join-round.npz")
    require(
        len(s.B) == 251741 and len(extras) == 250 and np.array_equal(s.B, full["B"]),
        "catalog or RHS mismatch",
    )
    b = s.bank
    bank = banks.Bank(b.sites, b.base, s.A, s.B, b.labels)
    pt = banks.decode((work / "join-623.point").read_bytes(), b"POINTS2")
    require(bank.verify(pt).tolist() == [623], "incorrect historical point")
    return s, bank, d, extras, original


def fingerprint(g):
    import hashlib

    h = hashlib.sha256()
    for a in [
        [g.bank.sites, g.bank.base, *g.bank.rows.shape],
        g.b,
        g.bank.rows.indptr,
        g.bank.rows.indices,
        g.bank.rows.data,
    ]:
        h.update(np.asarray(a, dtype="<i8").tobytes())
    return h.hexdigest()


def fresh(archive):
    from bundles_connect_follow import resume

    work = archive / "atg-bundles.I7Sm4FPE" / "connect"
    s = resume(
        SimpleNamespace(
            work=work,
            results=archive,
            binary=archive / FOUND / "release/latest/bin/larch3",
        ),
        "a-r0",
    )
    previous = np.load(archive / FOUND / "parity/join-round.npz")
    require(
        s.cuts[:250]
        == json.loads((archive / FOUND / "parity/join-round.json").read_text()),
        "cut order",
    )
    old = np.r_[np.arange(251491), s.extent + np.arange(250)]
    require(np.array_equal(s.B[old], previous["B"]), "altered parent")
    bank = banks.Bank(s.bank.sites, s.bank.base, s.A, s.B, s.bank.labels)
    return s, bank, previous, old


def task(archive, case):
    archive = Path(archive)
    if case == "fresh":
        s, bank, d, old = fresh(archive)
        active = old[d["active"][d["y"] > 1e-9]]
        g = Game(bank)
        return g, g.index(active), fingerprint(g)
    if case in ("pooled", "late"):
        s, bank, d, _, _ = pooled(archive)
        if case == "pooled":
            old = np.load(s.original / "allfull.npz")
            prev = json.loads((s.original / "allfull.json").read_text())
            require(
                [list(x) for x, v in s.extras[: len(prev)]] == [x for x, v in prev],
                "prior ordering",
            )
            d = old
        active = np.sort(d["active"][d["y"] > 1e-9])
        g = Game(bank)
        return g, g.index(active), fingerprint(g)
    f = archive / FOUND / "face" / case
    active = np.load(f / "initial.npy")
    pin = digest(f / "bank.txt")
    require(
        pin == json.loads((f / "trajectory.json").read_text())["sha"], "bad archive"
    )
    g = Game(f / "bank.txt")
    return g, g.index(active), fingerprint(g)
