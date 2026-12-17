"""Reprice d10 projections by terminal attachment before any new generation."""

import json
from pathlib import Path
from time import monotonic

import numpy as np
from active_parity_project import incidence
from alternatives_cover import chart, packed
from alternatives_growth import base_cli, load, panel
from alternatives_growth_merge import collect
from bundles_connect_fit import publish
from preserve_growth import add


def state(a):
    prev = a.work
    if a.source == "final":
        a.work = a.results / "atg-alternatives.IorJGfXi/growth"
    s = load(a)
    a.work = prev
    s.q = prev
    return s


def finish(s, a, pts, pool, allrows=None):
    if allrows is not None:
        (s.q / f"{a.name}-pool.json").write_text(json.dumps(list(allrows.items())))
    if not pool:
        (s.q / f"{a.name}-offers.json").write_text("[]")
        print("no offers", flush=True)
        return
    s.pt = pts[0]
    value = add(s, a.name, pool, pts)
    if a.publish or value > 625.00001:
        publish(s, s.act, s.y, s.extent, s.cuts, a.name + "-" + str(int(value) + 1))
    return value


def scan(a):
    s = state(a)
    pts = panel(s, a.points)
    ids = np.array(list(s.keys))
    proposals = {}
    pool = {}
    t = monotonic()
    hits = []
    counts = np.zeros(4, dtype=np.int64)
    visits = 0
    if a.menus:
        proposals, pool = collect(s, a.menus)
    else:
        for i in range(0, len(ids), 30000):
            sub = ids[i : i + 30000]
            rows = [s.keys[j] for j in sub]
            mat = incidence(rows, s.bank.sites)
            old = s.B[sub]
            out = chart(
                s.q / "chart.so",
                s.raw,
                packed(rows),
                np.full(len(rows), 10),
                visits=30000,
                arity=8,
            )
            improved = out[:, 0] - 1 + out[:, 2] - mat @ s.single
            ok = improved > old
            keep = np.flatnonzero(ok)
            if len(keep):
                gaps = (
                    improved[keep, None] - mat[keep] @ np.vstack([s.x, pts])[:, :667].T
                )
                for j, k in enumerate(keep):
                    key = rows[k]
                    pool[key] = int(improved[k])
                    if np.max(gaps[j]) > 1.0e-6:
                        proposals[key] = pool[key]
                        hits.append(
                            {
                                "index": int(sub[k]),
                                "old": int(old[k]),
                                "floor": pool[key],
                                "count": int(out[k, 0]),
                                "m": int(out[k, 1]),
                                "debit": int(out[k, 2]),
                                "capped": int(out[k, 3]),
                                "affected": int((gaps[j, 1:] > 0).sum()),
                                "lp": float(gaps[j, 0]),
                            }
                        )
            counts += [
                len(sub),
                int(((out[:, 1] >= 3) & (out[:, 1] <= 8)).sum()),
                int(out[:, 3].sum()),
                int(ok.sum()),
            ]
            visits += int(out[:, 4].sum())
            print(
                "prices",
                list(map(int, counts)),
                visits,
                len(proposals),
                round(monotonic() - t, 3),
                flush=True,
            )
        (s.q / f"{a.name}-hits.json").write_text(json.dumps(hits))
        # A lifted operand can change the parity of an old rounded sum.
        (s.q / f"{a.name}-raw.json").write_text(json.dumps(list(proposals.items())))
        proposals, _ = collect(s, [s.q / f"{a.name}-raw.json"])
    return finish(s, a, pts, proposals, pool)


if __name__ == "__main__":
    cli = base_cli(__doc__)
    cli.add_argument("--menus", nargs="+", type=Path)
    scan(cli.parse_args())
