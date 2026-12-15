"""Finite geometric controls and two previously published prefix archives.

Run without arguments for deterministic synthetic controls. With --archives,
read only the old prefix slates and their listed TREE files. No outcome is used.
"""

import argparse
import csv
import hashlib
import io
import json
import math
import time
from collections import Counter
from functools import lru_cache
from itertools import combinations
from pathlib import Path

import frontier_trials as ft
import geo_hull as h
import numpy as np
import realize_geometry as charts
import realize_trials as rt
from geo_hull import ALL, BITS, IDS, N, require

HISTORY = [
    ("atg-realize.tKbsBRi2", 7719301, ("train", "test"), 140),
    ("atg-survive.CYM2Q0qV", 7719302, ("test",), 60),
]


def synthetic():
    # The diagonal has two isolated tuples and no off-diagonal assignment.
    p = ((0, 0), (3, 3))
    q = (h.fold(p),)
    cost = np.zeros((N, 2), int)
    cost[:2, 1] = (2, -1)
    require(h.support(q, -cost) == 1 and h.support(p, -cost) == 0, "diagonal")
    require(h.margin(p, 0, cost) == (1, 0.5), "two-slot switch")
    volume = h.product_stats(p)
    require(volume[:4] == (2, 4, 0.5, 0.5), "diagonal probability")
    # Folded width is 2 sqrt(2). The diagonal segment has length two.
    require(
        abs(math.sqrt(2 * math.pi) * volume[4] - (2 * math.sqrt(2) - 2)) < 0.04, "width"
    )
    require(h.product_stats(p + (p[0],))[1:] == volume[1:], "duplicate label")
    require(h.product_stats(q)[2:] == (0, 0, 0, 0), "rectangular")
    require(h.margin(((5, 5),), 5, cost) == (np.inf, np.inf), "one word")

    rng = np.random.default_rng(815009)
    for _ in range(512):
        rows = tuple(
            h.product([int(rng.integers(256)) for _ in range(rng.integers(1, 4))])
            for _ in range(rng.integers(1, 5))
        )
        ids = np.array(
            [
                b
                for b in range(256)
                if any((b & lo) == lo and (b | hi) == hi for lo, hi in rows)
            ]
        )
        g = rng.integers(-8, 9, (4, N, 2))
        prices = g[:, np.arange(N), BITS[ids]].sum(axis=-1)
        require(np.array_equal(prices.max(1), h.support(rows, g)), "support")
        winner = ids[prices[0].argmin()]
        keep = ids != winner
        diff = prices[0, keep] - prices[0].min()
        dist = (BITS[ids[keep]] != BITS[winner]).sum(axis=1)
        gap, radius = h.margin(rows, winner, g[0])
        if len(diff):
            require(
                gap == diff.min()
                and np.isclose(radius, (diff / np.sqrt(2 * dist)).min()),
                "radius",
            )
        else:
            require(gap == np.inf and radius == np.inf, "singleton")
        if radius > 0 and np.isfinite(radius):
            # Move directly to the nearest competing supporting hyperplane.
            i = np.argmin(diff / np.sqrt(2 * dist))
            other = ids[keep][i]
            delta = np.zeros((N, 2))
            delta[np.arange(N), BITS[winner]] += diff[i] / (2 * dist[i])
            delta[np.arange(N), BITS[other]] -= diff[i] / (2 * dist[i])
            require(np.isclose(np.linalg.norm(delta), radius), "distance")
            trial = g[0] + delta
            hit = trial[np.arange(N), BITS[[winner, other]]].sum(axis=-1)
            require(np.allclose(hit, -h.support(rows, -trial)), "boundary")
        missing = h.support((h.fold(rows),), g) - h.support(rows, g)
        movement = np.ptp(g - g[0], axis=2).sum(axis=1)
        require(
            ((missing >= 0) & (missing <= missing[0] + movement)).all(), "oscillation"
        )
        # Removing the same constant in each slot must not change the gap.
        centered = g - g[:, :, [0]]
        require(
            np.array_equal(
                missing,
                h.support((h.fold(rows),), centered) - h.support(rows, centered),
            ),
            "gauge",
        )
    print(
        "512 products, support, margins, boundary ties, oscillation, diagonal width passed"
    )


def read(record, base, seed, pins):
    case = record["case"]
    x = ft.data(f"literal-{seed}/{case}")

    def decode(paths):
        literals = []
        for name in paths:
            p = Path(name)
            require(
                not p.is_absolute() and ".." not in p.parts and p.name != "4.pb",
                "prefix only",
            )
            payload = (base / p).read_bytes()
            pins.append((name, hashlib.sha256(payload).hexdigest()))
            literals.append(charts.literal(payload, x))
        return literals

    return (
        x,
        decode(record["prefix"]),
        {a["id"]: decode(a["paths"]) for a in record["candidates"]},
    )


def full_arrivals(x, prefix, offers, output):
    """Slow independent test by materializing and reclosing each new grammar."""
    oracle = charts.Oracle(x)
    initial = np.array([oracle.chart(prefix + offers[k]) for k in ALL])
    immediate = initial[-1] - initial[:-1]
    across = []
    for r in range(2):
        templates = [t for t in prefix if t.r == r]
        change = [
            i
            for i in range(N)
            if len({(t.bits >> i) & 1 for t in templates}) == 1
            and len({(t.bits >> i) & 1 for t in prefix}) == 2
        ]
        for k in (1, 2):
            records = []
            for group in combinations(change, k):
                for t in templates:
                    bits = t.bits
                    for i in group:
                        bits ^= 1 << i
                    top = rt.assignment(x, r, bits)[2]
                    actions = []
                    for genome in (t.genome, bytes(1 << int(a) for a in top)):
                        nxt = charts.Literal(r, bits, genome, (), 0)
                        a = np.array(
                            [oracle.chart(prefix + offers[i] + [nxt]) for i in ALL]
                        )
                        actions.append(a[-1] - a[:-1])
                    records.append(actions)
            a = np.asarray(records)
            across.append(
                np.column_stack(
                    (
                        a.mean(axis=0).T,
                        (a > 0).mean(axis=(0, 1)),
                        (immediate - a).clip(min=0).mean(axis=(0, 1)),
                        (a - immediate).clip(min=0).mean(axis=(0, 1)),
                    )
                )
            )
    require(np.allclose(np.mean(across, axis=0), output), "synthetic arrival")


def controls(row, x, prefix, offers, values):
    """Check that the driver never needs suffixes or case metadata."""
    reduced = {
        "candidates": [
            {"physical": i["physical"], "id": i["id"]}
            for i in reversed(row["candidates"])
        ]
    }
    mapped = h.features(
        reduced, x, list(reversed(prefix)), {k: v[::-1] for k, v in offers.items()}
    )
    for k in values:
        require(
            np.allclose(values[k], mapped[k], rtol=0, atol=1e-12), "order or metadata"
        )
    full_arrivals(x, prefix, offers, values["arrival"])
    m = h.Messages(x)
    rng = np.random.default_rng(123)
    for r in (0, 1):
        for bits in rng.integers(256, size=12):
            _, _, top, total = rt.assignment(x, r, int(bits))
            require(
                total == m.cost[r, bits] and np.array_equal(top, m.states[r, bits]),
                "ancestry",
            )
            z = rng.integers(4, size=len(m.sites))
            fitted = rt.assignment(x, r, int(bits), z)[3]
            slot, ext = m.probes([z])
            require(
                fitted == ext[0, r] + slot[0, np.arange(N), BITS[bits]].sum(),
                "fixed ancestry",
            )


@lru_cache(maxsize=2048)
def projector(ids):
    """Scaled integer orthogonal projector on the span of word differences."""
    relative = BITS[list(ids)].astype(object) - BITS[ids[0]]
    basis = []
    for v in relative:
        for u, d in basis:
            v = d * v - (u @ v) * u
            v = v // (math.gcd(*v) or 1)
        if v.any():
            basis.append((v, v @ v))
    require(basis, "expected at least two words")
    scale = math.lcm(*(d for _, d in basis))
    p = sum(np.outer(u, u) * (scale // d) for u, d in basis)
    require(np.array_equal(p @ p, p * scale), "projector")
    require(np.array_equal(relative @ p, relative * scale), "affine span")
    return p, scale, len(basis)


def assess(bank, trees, slot, ext, value, stats):
    """Diagnostic transfer from known exterior words to the fitted parent."""
    menu = h.Menu(trees, bank)
    actual = menu.root_prices(slot, ext)
    folded = menu.root_prices(slot, ext, folded=True)
    stats["actions"] += 1
    stats["immediate_gap"] += int(
        menu.price
        - min(bank.cost[r, h.indices(*menu.outer[r][0])].min() for r in (0, 1))
    )
    r = menu.root
    winner = menu.best[r]
    gap = value["runner_up"]
    rho = value["radius"]
    stats["current_tie"] += int(gap == 0)
    stats["multislot"] += int(rho < gap / math.sqrt(2) - 1e-9)
    stats["tilted_change"] += int(value["tilted_radius"] < rho - 1e-9)
    centers, _ = bank.probes([bank.states[r, winner]])
    dist = (BITS[menu.legal[r]] != BITS[winner]).sum(axis=1)
    maximum = dist.max()
    prices = (slot[..., 1] - slot[..., 0]) @ BITS[menu.legal[r]].T
    here = prices[:, np.flatnonzero(dist == 0)[0]]
    switched = here > prices.min(axis=1)
    changes = slot - centers
    norm2 = ((changes[..., 1] - changes[..., 0]) ** 2).sum(axis=1) / 2
    nontrivial = norm2 > 0
    safe = (norm2 + 1e-10 < rho * rho) & nontrivial
    coarse = (2 * maximum * norm2 < gap * gap) & nontrivial
    require(not (safe & switched).any() and not (coarse & ~safe).any(), "stability")
    stats["queries"] += len(slot)
    stats["changed_direction"] += int(nontrivial.sum())
    stats["coarse_safe"] += int(coarse.sum())
    stats["radius_safe"] += int(safe.sum())
    stats["strict_switch"] += int(switched.sum())
    # In a fixed menu only components parallel to the affine span of the
    # one-hot point differences matter. Test this without floating roundoff.
    p, scale, rank = projector(tuple(menu.legal[r]))
    motion = (changes[..., 1] - changes[..., 0]).astype(object)
    squared = ((motion @ p) * motion).sum(axis=1)
    keep = dist > 0
    losses = (centers[0, :, 1] - centers[0, :, 0]) @ (
        BITS[menu.legal[r][keep]] - BITS[winner]
    ).T
    require(int(losses.min()) == gap, "runner up")
    power = scale * losses.astype(object) ** 2
    sharper = (squared[:, None] * dist[keep] < power).all(axis=1) & nontrivial
    simple = (squared * int(maximum) < int(gap) ** 2 * scale) & nontrivial
    require(
        not (sharper & switched).any() and not ((safe | simple) & ~sharper).any(),
        "projected margin",
    )
    stats["rank_sum"] += rank
    stats["parallel_zero"] += int(((squared == 0) & nontrivial).sum())
    stats["projected_runner"] += int(simple.sum())
    stats["projected_radius"] += int(sharper.sum())
    # A directional support-function bound against ordinary runner-up gap.
    # It also sees large perturbations in a direction FAVORING the winner.
    saving = h.support(menu.rows[r], -changes) + changes[
        :, np.arange(N), BITS[winner]
    ].sum(axis=1)
    directional = (saving < gap) & nontrivial
    require(not (directional & switched).any(), "directional bound")
    stats["directional"] += int(directional.sum())
    stats["both"] += int(((directional | sharper) & nontrivial).sum())
    for r in (0, 1):
        outer = h.indices(*menu.outer[r][0])
        ids = menu.legal[r]
        t = outer[bank.cost[r, outer].argmin()]
        cost, extreme = bank.probes([bank.states[r, t]])
        physical = menu.root_prices(cost, extreme)[0, r]
        relaxed = menu.root_prices(cost, extreme, folded=True)[0, r]
        require(
            relaxed == bank.cost[r, t] and physical >= menu.costs[r] >= relaxed,
            "support sandwich",
        )
        alias = menu.costs[r] - relaxed
        require(np.all(actual[:, r] >= menu.costs[r]), "free root")
        direct = ext[:, r] + slot[:, np.arange(N), BITS[ids]].sum(axis=-1).min(axis=1)
        require(np.array_equal(actual[:, r], direct), "conditional")
        delta = actual[:, r] - folded[:, r]
        radius = np.ptp(cost - slot, axis=2).sum(axis=1)
        bound = int((delta + radius).min())
        require(bound >= physical - relaxed, "transfer")
        stats["roots"] += 1
        stats["alias_positive"] += int(alias > 0)
        stats["alias_sum"] += int(alias)
        stats["exact_z_sum"] += int(physical - relaxed)
        stats["exact_z_tight"] += int(physical == menu.costs[r])
        stats["probe_bound_sum"] += bound
        stats["probe_bound_tight"] += int(bound == alias)


def history(repo, dest):
    dest.mkdir(exist_ok=True, parents=True)
    table = io.StringIO()
    names = [v for fields in h.NAMES.values() for v in fields]
    writer = csv.writer(table, delimiter="\t", lineterminator="\n")
    writer.writerow(["archive", "case", "candidate_id", *names])
    summary = {}
    pins = []
    timing = {}
    for archive, seed, splits, expected in HISTORY:
        stats = Counter()
        p = repo / archive / "physical"
        records = [
            json.loads(line)
            for s in splits
            for line in (p / (s + ".jsonl")).read_text().splitlines()
        ]
        require(len(records) == expected, "archive size")
        elapsed = 0
        for i, row in enumerate(records):
            x, prefix, offers = read(row, p, seed, pins)
            start = time.process_time()
            fs = h.features(row, x, prefix, offers)
            elapsed += time.process_time() - start
            if i < 2:
                controls(row, x, prefix, offers, fs)
                stats["slates_reclosed"] += 1
            bank = h.Messages(x)
            require(np.array_equal(bank.cost, ft.scores(x)), "all 512 scores")
            stats["checked_words"] += 512
            hold = h.Menu(prefix, bank)
            slot, ext = h.contexts(bank, prefix, hold)
            for k, action in enumerate(IDS):
                values = np.concatenate([fs[block][k] for block in h.NAMES])
                assess(
                    bank,
                    prefix + offers[action],
                    slot,
                    ext,
                    dict(zip(names, values, strict=True)),
                    stats,
                )
                writer.writerow([archive, row["case"], action, *values])
            stats["founders"] += 1
        print(archive, elapsed, stats, flush=True)
        timing[archive] = elapsed
        summary[archive] = dict(stats)

    def save(name, data):
        path = dest / name
        if path.exists():
            require(path.read_text() == data, "changed " + name)
        else:
            path.write_text(data)

    save("prefix.tsv", table.getvalue())
    save("inputs.sha256", hashlib.sha256(repr(pins).encode()).hexdigest() + "\n")
    save("checks.json", json.dumps(summary, indent=2, sort_keys=True) + "\n")
    if not (dest / "timing.json").exists():
        save("timing.json", json.dumps(timing, indent=2, sort_keys=True) + "\n")


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--archives", type=Path)
    p.add_argument("--out", type=Path)
    args = p.parse_args()
    synthetic()
    if args.archives:
        require(args.out, "--out is required with --archives")
        history(args.archives, args.out)
