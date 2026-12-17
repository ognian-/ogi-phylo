"""Refit without this experiment's parity batch, then add only useful cuts."""

import json

import active_parity as ap
import memory_parity_merge as wire
import numpy as np
from bundles_connect_fit import publish, save
from preserve_growth import base_cli, load
from scipy.sparse import vstack


def thin(a):
    s = load(a)
    n = s.extent
    # cap-r0 includes 970 derived parity recipes in addition to the native
    # inherited cuts. All new parity families append to this list.
    parent = s.parent / "cap-r0-round.json"
    seed = json.loads(parent.read_text())
    if seed != s.cuts[: len(seed)]:
        raise ValueError("incompatible rounded prefix")
    keep = n + len(seed)
    active = s.act[s.y > 1.0e-9]
    paid = {
        int(j): v for j, v in zip(s.act, s.y, strict=True) if j >= keep and v > 1.0e-9
    }
    active = active[active < keep]
    A = s.A[:keep]
    B = s.B[:keep]
    h = ap.model(s.bank)
    ap.add(h, A[active], B[active])
    chosen = []
    while True:
        val, x, y, active = ap.restore(s.bank, A, B, active, h)
        print("prefix", len(chosen), val, chosen, flush=True)
        if val > 624.00001 or not paid:
            break
        ids = np.array(list(paid))
        deficit = s.B[ids] - s.A[ids] @ x
        if not (deficit > 1.0e-6).any():
            break
        j = int(ids[np.argmax(deficit * np.array(list(paid.values())))])
        chosen.append(j)
        del paid[j]
        row = s.A[[j]]
        rhs = s.B[[j]]
        ap.add(h, row, rhs)
        active = np.r_[active, len(B)]
        A = vstack([A, row], format="csr")
        B = np.r_[B, rhs]
    s.A, s.B, s.act, s.x, s.y = A, B, active, x, y
    s.cuts = seed + [s.cuts[j - n] for j in chosen]
    save(s, a.name)
    if a.publish or val > 624.00001:
        publish(s, active, y, n, s.cuts, a.name + "-" + str(int(val) + 1))


if __name__ == "__main__":
    cli = base_cli(__doc__)
    cli.add_argument(
        "--plain",
        action="store_true",
        help="fit original primitive rows only, dropping even inherited rounded rows",
    )
    a = cli.parse_args()
    if a.plain:
        s = load(a)
        _, primitives, old = wire.parse(s.path)
        n = len(primitives)
        rows = np.r_[np.arange(n), np.arange(n + len(old), s.extent)]
        active = np.flatnonzero(np.isin(rows, s.act[s.y > 1.0e-9]))
        val, x, y, act = ap.restore(s.bank, s.A[rows], s.B[rows], active)
        print("plain", len(rows), val, flush=True)
        if a.publish or val > 624.00001:
            publish(s, rows[act], y, s.extent, [], a.name + "-" + str(int(val) + 1))
    else:
        thin(a)
