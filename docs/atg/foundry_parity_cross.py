"""Follow the same integer challenges through each d10 projection expansion."""

import json

import active_parity as ap
import construct_records_bank as banks
import memory_parity_merge as wire
import numpy as np
from active_parity_project import incidence, price, trials
from active_parity_survivor import nearby, strengthen
from foundry_parity import combine, load


def check(s, point):
    b = s.bank
    full = banks.Bank(b.sites, b.base, s.A, s.B, b.labels)
    return full.evaluate(point[None, :])[:, 0]


def challenge(a):
    s, d = load(a, "rescue-11")
    q = s.q
    labels = strengthen(s)
    b = s.bank
    names = ["merge-622", "rescue-0-623", "rescue-8-622", "rescue-11-622"]
    for name in names:
        point = banks.decode((q / (name + ".point")).read_bytes(), b"POINTS2")[0]
        full = check(s, point)
        st = point[: b.sites].sum()
        print(
            name,
            "score",
            b.base + st,
            "occ",
            [(k, int(point[v])) for k, v in labels.items() if point[v]],
            "missed",
            int((full < 0).sum()),
            "worst",
            int(full.min()),
            flush=True,
        )
    wire.require((full >= 0).all() and b.base + st == 622, "unverified challenge")
    x = d["x"]
    y = d["y"]
    act = d["active"]
    for step in range(a.rounds):
        if step == 0:
            new = {
                tuple(k): int(v) for k, v in json.loads((q / "grow.json").read_text())
            }
        else:
            # Search all single swaps on paid projections, charging the cheaper
            # pattern representative at the current integer challenge.
            seeds = [s.keys[i] for i in act[y > 1e-9] if i in s.keys]
            known = set(s.keys.values())
            rows = [
                r
                for r in dict.fromkeys(trials(s.codes, seeds, point, True))
                if r not in known
            ]
            if not rows:
                break
            est = price(s.original / "contacts.so", s.raw, rows)
            mat = incidence(rows, b.columns)
            rhs = est[:, 0] - 1 + est[:, 2] - mat[:, : b.sites] @ s.single
            gap = rhs - mat @ point
            fit = rhs - mat @ x
            ids = np.flatnonzero((gap > 0) | (fit > 1e-6))
            print(
                "trials", len(rows), sum(gap > 0), sum(fit > 1e-6), len(ids), flush=True
            )
            new = {rows[i]: int(rhs[i]) for i in ids}
        if not combine(s, new):
            break
        v, x, y, act = ap.restore(b, s.A, s.B, act[y > 1e-9])
        print("cross", step, v, len(s.B), flush=True)
        s.snapshot("cross", act, x, y)
        if v > 622.00001:
            s.transfer("cross-" + str(int(v) + 1), act, y)
            break
        gap = check(s, point)
        print("missed", int((gap < 0).sum()), int(gap.min()), flush=True)
        if (gap < 0).any():
            point = nearby(s, x, act)
            if point is None:
                break
        wire.require((check(s, point) >= 0).all(), "invalid point")
        goal = b.base + point[: b.sites].sum()
        (q / f"cross-{step}-{goal}.point").write_bytes(banks.wire(point[None, :]))
        print("survival", goal, flush=True)


if __name__ == "__main__":
    cli = ap.args(__doc__)
    cli.add_argument("--rounds", type=int, default=3)
    challenge(cli.parse_args())
