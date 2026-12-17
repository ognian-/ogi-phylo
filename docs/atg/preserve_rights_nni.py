"""Exploratory one-NNI access from the full finite opening language."""

import argparse
import json
from itertools import batched
from pathlib import Path
from time import process_time_ns

import numpy as np

from bundles_paired import assign
from bundles_paired_witness import identify, ordered
from construct_panel_donors import seal
from preserve_rights import (
    SEED,
    Landscape,
    Pair,
    digest,
    encode_source,
    ft,
    layout,
    read_rows,
    require,
    rooted,
    rotate,
    snapshot,
    table,
    template,
)
from preserve_rights_open import verify_pins


def neighbors(t):
    """Enumerate both rooted exchanges around every internal edge."""
    if isinstance(t, str):
        return
    for p, out in (t, t[::-1]):
        if not isinstance(p, str):
            left, right = p
            yield ((left, out), right)
            yield ((right, out), left)
            for u in neighbors(p):
                yield (u, out)


def scans(x, s, codes, price):
    g = Landscape(x)
    data = {}
    for code in codes:
        t = layout(s, ft.tree(x, 0, int(code)))
        base = g.score(t)
        require(base >= price, "better opening already reachable")
        best = base
        winner = t
        direct = 0
        count = 0
        keys = set()
        for u in neighbors(t):
            count += 1
            q = g.score(u)
            if q < best:
                best, winner = q, u
            if q < price:
                direct += 1
                keys.add(rooted(u))
        require(count == 52 and len(keys) == direct, "NNI inventory")
        # Independent local Fitch masks, versus direct whole-tree rescoring.
        signed = g.moves(t)
        lookup = {rooted(t2) for gain, t2 in signed.values() if base - gain < price}
        require(lookup == keys, "local move mismatch")
        data[int(code)] = (best, base, winner, keys, count)
    return data


def run(archive, check):
    root = archive / "rights"
    verify_pins(root / "ready.json")
    rows = read_rows(root / "roster.tsv")
    base = root / "nni"
    outcomes = []
    profiles = []
    times = []
    for thin, broad in batched(rows, 2, strict=True):
        start = process_time_ns()
        case = thin["case"]
        x0 = ft.data(f"literal-{SEED}/{case}")
        s = template(json.loads(thin["scaffold"]))
        anchor, target = int(thin["anchor"]), int(thin["target"])
        price = int(thin["admission"])
        actual = ordered(root / "search" / case / "thin/run/grammar-000000/witness.pb")[
            0
        ]
        _, a, k = identify(x0, actual)
        require(a == anchor, "wrong scaffold")
        leader = k ^ target
        x = rotate(x0, target, anchor)
        model = Pair(x, s)
        small, large = model.support(
            np.array([int(r["matched"]) for r in (thin, broad)])
        )
        require(
            small[leader] and large[leader] and (small <= large).all(), "bad language"
        )
        data = scans(x, s, np.flatnonzero(large), price)
        require(data[leader][1] == price, "changed price")
        for code, (best, original, _, keys, n) in data.items():
            profiles.append(
                {
                    "case": case,
                    "code": code,
                    "thin": int(small[code]),
                    "incumbent": int(code == leader),
                    "price": price,
                    "source": original,
                    "best": best,
                    "improving": len(keys),
                    "examined": n,
                }
            )
        languages = {
            "incumbent": [leader],
            "thin": np.flatnonzero(small).tolist(),
            "broad": list(data),
        }
        for rule, codes in languages.items():
            code = min(codes, key=lambda v: (data[v][0], data[v][1], v != leader, v))
            best, original, winner, _, _ = data[code]
            states, cost = assign(x, winner)
            require(best == cost and cost <= price, "Sankoff replay")
            donor = base / case / (rule + ".pb")
            if not check:
                donor.parent.mkdir(parents=True, exist_ok=True)
                encode_source(donor, x["reference"].encode(), [(winner, states)])
            require(snapshot(donor)[2] == cost, "donor price")
            usable = set().union(*(data[c][3] for c in codes))
            out = {
                "case": case,
                "arm": rule,
                "template_count": len(codes),
                "examined": sum(data[c][4] for c in codes),
                "price": price,
                "parent_code": code,
                "parent_slack": original - price,
                "best": cost,
                "gain": price - cost,
                "improving": len(usable),
                "outside": len(usable - data[leader][3]),
                "sha256": digest(donor),
            }
            for slack in [0, 1, 2, 3]:
                out[f"best_{slack}"] = min(
                    data[c][0] for c in codes if data[c][1] <= price + slack
                )
            outcomes.append(out)
        times.append({"case": case, "process_ns": process_time_ns() - start})
        print(case, price, *[r["best"] for r in outcomes[-3:]], flush=True)
    file = base / "summary.tsv"
    table(file, outcomes, check=check or file.exists())
    visits = base / "exchanges.tsv"
    table(visits, profiles, check=check or visits.exists())
    duration = base / "cost.tsv"
    if not check and not duration.exists():
        table(duration, times)
    seal(
        base / "lock.json",
        [
            Path(__file__).resolve(),
            root / "ready.json",
            root / "native.tsv",
            file,
            visits,
            duration,
            *sorted(base.glob("test-*/*.pb")),
        ],
        check,
    )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.archive.resolve(), args.check)
