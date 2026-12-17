"""Audit the combined d10 challenge and refit the two last numerical continuations."""

import json

import active_parity as ap
import construct_records_bank as banks
import memory_parity_merge as wire
import numpy as np
from active_parity_project import incidence
from active_parity_survivor import nearby, strengthen
from foundry_parity import load
from foundry_parity_control import probe
from foundry_parity_round import parity, publish, round_pairs
from scipy.sparse import vstack


def audit(a):
    s, _ = load(a, "native-probe")
    pt = banks.decode((a.work / "native-623.point").read_bytes(), b"POINTS2")
    labels = strengthen(s)
    b = s.bank
    full = banks.Bank(b.sites, b.base, s.A, s.B, b.labels)
    wire.require(full.verify(pt).tolist() == [623], "wrong combined score")
    print(
        "verified",
        len(s.B),
        [(k, int(pt[0, i])) for k, i in labels.items() if pt[0, i]],
        flush=True,
    )
    for arm in ("direct", "regrow", "probe"):
        path = a.results / "atg-foundry.uqqJNBeF/release" / arm
        for f in ("source.pb", "prior.txt"):
            wire.require(
                (path / f).read_bytes() == (ap.inputs(a.results) / f).read_bytes(),
                "foreign source",
            )
        bank = banks.load(path / "bank.txt")
        wire.require(
            bank.labels == b.labels and bank.columns == b.columns,
            "wrong occurrence order",
        )
        wire.require(bank.verify(pt).tolist() == [623], "wrong arm score")
        print(arm, len(bank.rhs), int((bank.evaluate(pt) < 0).sum()), flush=True)


def final(a):
    s, d = load(a, "follow")
    b = s.bank
    pt = banks.decode((a.work / "native-623.point").read_bytes(), b"POINTS2")
    # Both continuations preserve all native-probe rows in their original order.
    wire.require(
        (a.work / "net-native-probe.json").read_bytes()
        == (a.work / "native-probe.json").read_bytes(),
        "tightened support order",
    )
    initial = json.loads((a.work / "native-probe.json").read_text())
    wire.require(
        initial == json.loads((a.work / "follow.json").read_text())[: len(initial)],
        "appended support order",
    )
    base = np.load(a.work / "native-probe.npz")["B"]
    tight = np.load(a.work / "net-native-probe.npz")["B"]
    wire.require(
        (s.B[: len(base)] >= base).all() and (tight >= base).all(),
        "mismatched branches",
    )
    s.B[: len(base)] = np.maximum(s.B[: len(base)], tight)
    strengthen(s)
    active = d["active"][d["y"] > 1e-9]
    value, x, y, act = ap.restore(b, s.A, s.B, active)
    full = banks.Bank(b.sites, b.base, s.A, s.B, b.labels)
    print(
        "join",
        value,
        len(s.B),
        "missed 623",
        int((full.evaluate(pt) < 0).sum()),
        flush=True,
    )
    s.snapshot("join", act, x, y)
    _, prim, cuts = wire.parse(s.path)
    org = len(s.B)
    mass = np.zeros(org)
    mass[act] = y
    offers = parity(s, x, mass, len(prim) + len(cuts), org, len(prim))
    if offers:
        matrix, rhs = round_pairs(s.A, s.B, incidence(offers, org))
        s.A = vstack([s.A, matrix], format="csr")
        s.B = np.r_[s.B, rhs]
        act = np.r_[act, np.arange(org, len(s.B))]
        value, x, y, act = ap.restore(b, s.A, s.B, act)
        print("rounded", value, len(s.B), sum(y[act >= org] > 1e-9), flush=True)
    (a.work / "join-round.json").write_text(json.dumps(offers))
    np.savez(a.work / "join-round.npz", x=x, y=y, active=act, B=s.B)
    publish(s, act, y, org, offers, "join-" + str(int(value) + 1))


def rescue(a):
    s, _ = load(a, "join")
    labels = strengthen(s)
    b = s.bank
    recipes = json.loads((a.work / "join-round.json").read_text())
    _, prim, cuts = wire.parse(s.path)
    for recipe in recipes:
        wire.require(
            recipe
            and sorted(set(recipe)) == recipe
            and all(
                0 <= i < len(s.B) and not len(prim) <= i < len(prim) + len(cuts)
                for i in recipe
            ),
            "invalid rounded ingredient",
        )
    if recipes:
        mat, rhs = round_pairs(s.A, s.B, incidence(recipes, len(s.B)))
        s.A = vstack([s.A, mat], format="csr")
        s.B = np.r_[s.B, rhs]
    d = np.load(a.work / "join-round.npz")
    wire.require(np.array_equal(s.B, d["B"]), "right side mismatch")
    if a.stage == "price":
        pt = probe(s, d, "priced-622", goal=622, mode="priced", limit=45)
    else:
        pt = nearby(s, d["x"], d["active"])
    if pt is None:
        return
    full = banks.Bank(b.sites, b.base, s.A, s.B, b.labels)
    goal = full.verify(pt[None, :])[0]
    wire.require(
        banks.load(a.work / "join-622/bank.txt").verify(pt[None, :])[0] == goal,
        "publication",
    )
    print(
        "verified",
        goal,
        len(s.B),
        [(k, int(pt[i])) for k, i in labels.items() if pt[i]],
        flush=True,
    )
    (a.work / f"join-{goal}.point").write_bytes(banks.wire(pt[None, :]))


if __name__ == "__main__":
    cli = ap.args(__doc__)
    cli.add_argument("stage", choices=["audit", "join", "rescue", "price"])
    a = cli.parse_args()
    {"audit": audit, "join": final, "rescue": rescue, "price": rescue}[a.stage](a)
