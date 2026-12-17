"""Cross-price native d10 discoveries and refit their joint support."""

from pathlib import Path

import active_parity as ap
import construct_records_bank as banks
import memory_parity_merge as wire
import numpy as np
from active_parity_project import incidence, price
from active_parity_survivor import nearby
from foundry_parity import combine, load

VARIABLE = "merge-622", "rescue-0-623", "rescue-8-622", "rescue-11-622", "cross-622"


def cross(a, arm):
    path = a.native / arm
    src = ap.inputs(a.results)
    for f in ("source.pb", "prior.txt"):
        wire.require(
            (path / f).read_bytes() == (src / f).read_bytes(), "foreign source"
        )
    points = np.vstack(
        [
            banks.decode((a.work / (n + ".point")).read_bytes(), b"POINTS2")
            for n in VARIABLE
        ]
    )
    b = banks.load(path / "bank.txt")
    wire.require(
        tuple(b.objective(points)) == (622, 623, 622, 622, 622), "wrong objective"
    )
    slack = b.evaluate(points)
    print(
        arm,
        "rows",
        len(slack),
        "missed",
        list(map(int, np.sum(slack < 0, axis=0))),
        "worst",
        list(map(int, slack.min(axis=0))),
        flush=True,
    )
    return b, points


def combine_native(a):
    s, d = load(a, "cross")
    act = d["active"]
    x = d["x"]
    y = d["y"]
    b = s.bank
    for arm in a.arms:
        bank, points = cross(a, arm)
        wire.require(
            bank.labels == b.labels and bank.columns == b.columns,
            "wrong occurrence order",
        )
        _, rows, _ = wire.parse(a.native / arm / "bank.txt")
        known = {r: s.B[i] for i, r in s.keys.items()}
        candidates = {}
        for rec, recipe in rows:
            if not recipe.startswith((b"P 5 ", b"P 6 ")):
                continue
            _, value, d, n, *tail = rec.split()
            wire.require(
                int(d) == 1
                and int(n) * 2 == len(tail)
                and all(t == b"1" for t in tail[1::2]),
                "nonunit",
            )
            r = tuple(map(int, tail[::2]))
            if r in known and known[r] >= int(value):
                continue
            candidates[r] = max(candidates.get(r, 0), int(value))
        if not candidates:
            continue
        refs = list(candidates)
        est = price(s.original / "contacts.so", s.raw, refs)
        rhs = est[:, 0] - 1 + est[:, 2] - incidence(refs, b.sites) @ s.single
        for i, k in enumerate(refs):
            candidates[k] = max(int(rhs[i]), candidates[k])
        if not combine(s, candidates):
            continue
        v, x, y, act = ap.restore(b, s.A, s.B, act[y > 1e-9])
        s.snapshot("native-" + arm, act, x, y)
        full = banks.Bank(b.sites, b.base, s.A, s.B, b.labels)
        print(
            "merged misses",
            list(map(int, np.sum(full.evaluate(points) < 0, axis=0))),
            flush=True,
        )
        print("native", arm, v, len(s.B), flush=True)
        if v > 622.00001:
            s.transfer("native-" + arm + "-" + str(int(v) + 1), act, y)
    if a.regenerate:
        p = nearby(s, x, act)
        if p is not None:
            full = banks.Bank(b.sites, b.base, s.A, s.B, b.labels)
            goal = full.verify(p[None, :])[0]
            print("regenerated", goal, flush=True)
            (a.work / f"native-{goal}.point").write_bytes(banks.wire(p[None, :]))


if __name__ == "__main__":
    cli = ap.args(__doc__)
    cli.add_argument("arms", nargs="+")
    cli.add_argument("--check-only", action="store_true")
    cli.add_argument("--regenerate", action="store_true")

    cli.add_argument("--native", type=Path)
    a = cli.parse_args()
    a.native = a.native or a.results / "atg-foundry.uqqJNBeF/release"
    if a.check_only:
        for name in a.arms:
            cross(a, name)
    else:
        combine_native(a)
