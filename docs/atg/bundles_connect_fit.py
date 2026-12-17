"""Refit enlarged d10 banks and publish ordinary v5 weighted receipts."""

import json
from time import monotonic

import active_parity as ap
import memory_parity_merge as wire
import numpy as np
from active_parity_project import incidence
from active_parity_survivor import strengthen
from bundles_connect import start
from foundry_parity import combine
from foundry_parity_round import parity, publish, round_pairs
from scipy.sparse import vstack


def read(s, name):
    return {
        tuple(row): int(v)
        for row, v in json.loads((s.q / (name + ".json")).read_text())
    }


def attach(s):
    n = len(s.B)
    mat, rhs = round_pairs(s.A, s.B, incidence(s.cuts, n))
    s.A = vstack([s.A, mat], format="csr")
    s.B = np.r_[s.B, rhs]
    s.extent = n
    return n


def save(s, tag):
    n = s.extent
    (s.q / f"{tag}.json").write_text(json.dumps(s.extras))
    (s.q / f"{tag}-round.json").write_text(json.dumps(s.cuts))
    np.savez(s.q / f"{tag}.npz", B=s.B[:n], x=s.x)
    np.savez(s.q / f"{tag}-round.npz", B=s.B, x=s.x, y=s.y, active=s.act)
    print("saved", tag, n, len(s.B), flush=True)


def refit(s, tag, base):
    n = attach(s)
    tmp = s.act[s.y > 1e-9]
    oldact = np.where(tmp < base, tmp, tmp - base + n)
    v, s.x, s.y, s.act = ap.restore(s.bank, s.A, s.B, oldact)
    slack = s.A @ s.pt - s.B
    print(
        "fit",
        tag,
        v,
        len(s.B),
        "misses",
        int(sum(slack < 0)),
        int(slack.min()),
        flush=True,
    )
    save(s, tag)
    return v


def close(s, tag):
    org = s.extent
    _, prim, cuts = wire.parse(s.path)
    mass = np.zeros(len(s.B))
    mass[s.act] = s.y
    new = parity(
        s, s.x, mass, len(prim) + len(cuts), org, len(prim), passes=12, limit=360
    )
    known = {tuple(k) for k in s.cuts}
    batch = [r for r in new if r not in known]
    if not batch:
        return
    mat, rhs = round_pairs(s.A[:org], s.B[:org], incidence(batch, org))
    s.A = vstack([s.A, mat], format="csr")
    s.B = np.r_[s.B, rhs]
    s.cuts.extend(batch)
    v, s.x, s.y, s.act = ap.restore(s.bank, s.A, s.B, s.act[s.y > 1e-9])
    slack = s.A @ s.pt - s.B
    print(
        "rounded",
        tag,
        v,
        len(s.B),
        "misses",
        int(sum(slack < 0)),
        int(slack.min()),
        flush=True,
    )
    save(s, tag)


def main(a):
    s = start(a)
    base = len(s.B)
    t = monotonic()
    for arm in a.arms:
        rows = read(s, arm)
        combine(s, rows)
    strengthen(s)
    refit(s, a.label, base)
    for k in range(a.rounds):
        close(s, a.label + "-r" + str(k))
    value = s.bank.base + s.x[: s.bank.sites].sum()
    print("elapsed", round(monotonic() - t, 2), "value", value, flush=True)
    if value > 622.00001 or a.publish:
        publish(s, s.act, s.y, s.extent, s.cuts, a.label + "-" + str(int(value) + 1))


if __name__ == "__main__":
    cli = ap.args(__doc__)
    cli.add_argument("label")
    cli.add_argument("arms", nargs="+")
    cli.add_argument("--rounds", type=int, default=0)
    cli.add_argument("--publish", action="store_true")
    main(cli.parse_args())
