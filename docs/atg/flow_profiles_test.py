"""Prefix-only checks for the temporal fingerprints."""

import argparse
import hashlib
import json
import math
import time
from collections import Counter
from pathlib import Path

import flow_profiles as f
import frontier_trials as ft
import geo_panel as panel
import numpy as np
from geo_hull import require
from realize_geometry import MASKS, pool


def small():
    require(abs(f.angle([1, 0], [-1, 0]) - math.pi) < 1e-14, "sign")
    require(f.angle([0, 0], [1, 1]) == 0, "absent")
    require(abs(f.maximum(0, 0) - 1 / math.sqrt(math.pi)) < 1e-14, "centred maximum")
    stage = {"B": 8, "contacts": ["A/x", "A/y", "A/z"]}
    losing = f.Folded(
        stage,
        {
            "root": "A",
            "B": 11,
            "single": [10, 11, 11],
            "pairs": [[0, 1, 9], [0, 2, 9], [1, 2, 10]],
        },
    )
    winning = f.Folded(stage, {"root": "B", "B": 8, "single": [None] * 3, "pairs": []})
    mem = {}
    for i in range(2):
        hit = f.grammar_summary(
            [losing, winning], {"anchor": "A/x", "partner": "A/y"}, set(), mem
        )
        h = dict(zip(f.NAMES["grammar"], hit, strict=True))
        require(
            h["A_strict"]
            and h["A_hidden"]
            and h["A_thirds"] == 1
            and h["A_retained"] == i,
            "three pair intersections on losing root",
        )
        require(h["A_matched"] == 2 * i and not h["B_x"] and not h["B_y"], "missing")
        require(
            h["global_joint"] == 0
            and h["losing_roots"] == 1
            and 0 < h["gaussian_joint"] < 1,
            "envelope hides pair",
        )
    print(
        "synthetic signed angles, Gaussian expectation, masked loss and repeated support passed"
    )


def audit(record, totals):
    row, x, prefix, offers = panel.decode(record)
    start = time.process_time()
    fields = f.series(row, x, prefix, offers)
    elapsed = time.process_time() - start
    cols = {
        k: {s: a[:, :, j] for j, s in enumerate(f.NAMES[k])} for k, a in fields.items()
    }
    site, gram, phys = (cols[k] for k in ("site", "grammar", "physical"))
    costs = np.asarray(ft.scores(x))
    items = {c["id"]: c for c in row["candidates"]}
    names = ft.names(x)

    def products(trees):
        support = [set(), set()]
        for (root, genome), mask in pool(trees).items():
            support[root].update(
                (genome, int(w)) for w in np.flatnonzero(MASKS & ~mask == 0)
            )
        price = [min(costs[r, w] for _, w in ids) for r, ids in enumerate(support)]
        return support, price

    history = {}
    for t, stage in enumerate(row["stages"]):
        old = [prefix[i] for i in stage["input"]]
        base, bp = products(old)
        for i, k in enumerate(f.IDS):
            action = items[k]
            xp = action["anchor"]
            yp = action["partner"]
            rights = [names[s] for s in action["installed"]]
            after, ap = products(old + offers[k])
            require(phys["total_gain"][t, i] == min(bp) - min(ap), "physical")
            if t == 2:
                require(min(ap) == action["physical"]["after"], "latest")
            anchored = []
            for r, label in enumerate(ft.ROOTS):

                def get(d, key, label=label, t=t, i=i):
                    return d[label + "_" + key][t, i]

                ids = after[r]
                fresh = ids - base[r]
                winners = {g for g, w in ids if costs[r, w] == ap[r]}
                previous, prior_winners = history.get((i, r), (set(), set()))
                for field, v in {
                    "gain": bp[r] - ap[r],
                    "debit": bp[r] - min(bp),
                    "after_debit": ap[r] - min(ap),
                    "added_retained": len(fresh & previous),
                    "volume_change": len(fresh),
                    "prior_added": len(previous),
                    "winning_keys": len(winners),
                    "keys_kept": len(prior_winners & winners),
                    "prior_winning_keys": len(prior_winners),
                    "added_words": len({w for g, w in ids} - {w for g, w in base[r]}),
                    "joint_key": len(
                        {
                            g
                            for g, w in ids
                            if len(rights) == 2
                            and all(
                                a == r and ((w >> j) & 1) == v for a, j, v in rights
                            )
                        }
                    ),
                }.items():
                    require(get(phys, field) == v, field)
                history[i, r] = fresh, winners
                require(
                    get(site, "saving") - get(site, "loss") == bp[r] - ap[r],
                    "signed price",
                )
                require(0 <= get(site, "lag_angle") <= math.pi, "angle")
                root = next(q for q in stage["roots"] if q["root"] == label)
                singles = {
                    s: c
                    for s, c in zip(stage["contacts"], root["single"], strict=True)
                    if c is not None
                }
                pairs = {
                    frozenset((stage["contacts"][u], stage["contacts"][v])): cost
                    for u, v, cost in root["pairs"]
                }

                def support(s, singles=singles, pairs=pairs, xp=xp, yp=yp):
                    return {
                        z
                        for z in singles
                        if s in singles
                        and z not in (xp, yp)
                        and pairs[frozenset((s, z))] < min(singles[s], singles[z])
                    }

                a, b = support(xp), support(yp)
                one = singles.get(xp, root["B"])
                two = singles.get(yp, root["B"])
                both = pairs.get(frozenset((xp, yp)), min(one, two))
                vote = both < min(one, two)
                anchored.append((one, two, both))
                for field, v in {
                    "x": xp in singles,
                    "y": yp in singles,
                    "debit": root["B"] - stage["B"],
                    "gx": root["B"] - one,
                    "gy": root["B"] - two,
                    "gain": root["B"] - both,
                    "strict": vote,
                    "hidden": vote and root["B"] > stage["B"],
                    "agreement": len(a & b),
                    "thirds": vote * len(a & b),
                    "breadth": len(a | b),
                    "joint_price_margin": stage["B"] - both,
                }.items():
                    require(get(gram, field) == v, field)
            a, b, c = (min(z) for z in zip(*anchored, strict=True))
            require(
                gram["global_gain"][t, i] == stage["B"] - c
                and gram["global_joint"][t, i] == min(a, b) - c,
                "folded envelope",
            )
            totals.update(
                {
                    "offers": 1,
                    "root_switch": int(phys["winner_switch"][t, i]),
                    "strict": int(gram["breadth_roots"][t, i] > 0),
                    "losing": int(gram["losing_roots"][t, i] > 0),
                    "masked": int(
                        gram["losing_roots"][t, i] > 0
                        and gram["global_joint"][t, i] == 0
                    ),
                    "thirds": int(sum(gram[z + "_thirds"][t, i] for z in ft.ROOTS) > 0),
                    "shared_key": int(
                        sum(phys[z + "_joint_key"][t, i] for z in ft.ROOTS) > 0
                    ),
                    "absent_x": int(not any(gram[z + "_x"][t, i] for z in ft.ROOTS)),
                    "absent_y": int(
                        yp is not None
                        and not any(gram[z + "_y"][t, i] for z in ft.ROOTS)
                    ),
                    "lag_angle": int(
                        any(gram[z + "_lag_angle"][t, i] > 1e-10 for z in ft.ROOTS)
                    ),
                }
            )
    totals.update({"founders": 1, "stages": 3})
    if totals["founders"] <= 3:
        # Fixed current offers are the only retrospectively priced objects.
        # Altering the last prefix literal must leave earlier rows intact.
        test = f.series(
            {"stages": row["stages"], "candidates": list(reversed(row["candidates"]))},
            x,
            [*prefix[:-1], prefix[1]],
            {k: v[::-1] for k, v in offers.items()},
        )
        for name, val in fields.items():
            require(np.allclose(test[name][:2], val[:2]), "future stage leak")
    return elapsed


def run(root, dest):
    folder = root / "panel"
    payload = (folder / "prefix.jsonl").read_bytes()
    pin = hashlib.sha256(payload).hexdigest()
    require(
        pin
        == json.loads((folder / "manifest.json").read_text())["files"]["prefix.jsonl"],
        "pin",
    )
    records = [json.loads(line) for line in payload.splitlines()]
    panel.validate(records)
    totals = {}
    elapsed = 0
    for row in records:
        name = row["uid"].split("/")[0]
        elapsed += audit(row, totals.setdefault(name, Counter()))
    data = (
        json.dumps(
            {"sha256": pin, "counts": totals, "fields": f.NAMES},
            indent=2,
            sort_keys=True,
        )
        + "\n"
    )
    dest.mkdir(exist_ok=True, parents=True)
    stats = dest / "checks.json"
    if stats.exists():
        require(stats.read_text() == data, "changed checks")
    else:
        stats.write_text(data)
        (dest / "cpu.txt").write_text(f"{elapsed:.6f}\n")
    print(totals, elapsed)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--archives", type=Path)
    p.add_argument("--out", type=Path)
    args = p.parse_args()
    small()
    if args.archives:
        require(args.out, "--out")
        run(args.archives, args.out)
