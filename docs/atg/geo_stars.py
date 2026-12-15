"""E2. Local and shared edge fields on two observed contact-price menus.

The public entry point is features(row, x, prefix, offers). Operators act
only on prices and packages known when making the decision. There is no
proof contribution from a path or a matrix entry. See geo_stars.md.
"""

import argparse
import json
import time
from collections import Counter
from dataclasses import dataclass
from pathlib import Path

import frontier_geometry as fg
import numpy as np
import realize_geometry as rg
import survive_predict as forecast
from directed_geometry import block, check

BLOCKS = ("path", "first", "side", "local", "correction", "shared")
CONTEXTS = ("physical", "folded")
GRAPHS = ("directed", "interaction")
NAMES = {
    key: tuple(
        f"{context}_{kind}_{window}_{action}"
        for context in CONTEXTS
        for kind in GRAPHS
        for window in ("old_now", "now_now")
        for action in ("out", "in", "pair")
    )
    for key in BLOCKS
}


@dataclass
class Star:
    ids: np.ndarray
    orientation: np.ndarray
    lap: np.ndarray
    split: int


@dataclass
class System:
    edges: tuple
    signs: np.ndarray
    copies: np.ndarray
    stars: list


def assemble(stages, arcs):
    """One variable per directed edge, expressed in the source sheet.

    A negative edge enters its target with a minus sign. Keep one star per
    marked vertex with both incoming and outgoing edges, as in fg.response.
    Unrepresented edges can still influence a block via its radius-two fan.
    """
    g = fg.lift(stages, arcs)
    index, signs, copies, stars = {}, [], [], []
    for t, snap in enumerate(stages):
        for v in snap.names:
            u = (t, v)
            vertex = t, v, 0
            k = len(g.rev[vertex])
            size = k + len(g.adj[vertex])
            if not k or k == size:
                continue
            check(
                size <= fg.PLAN["max_degree"]
                and g.products(vertex) <= fg.PLAN["max_products_per_vertex"],
                "local cap",
            )
            b = block(g, vertex, None)
            ports = [(((p, x), u), 1 - 2 * a) for p, x, a in b.incoming]
            ports += [((u, (q, y)), 1 - 2 * c) for q, y, c in b.outgoing]
            ids = []
            for edge, sign in ports:
                if edge not in index:
                    index[edge] = len(index)
                    signs.append(sign)
                    copies.append(0)
                i = index[edge]
                check(signs[i] == sign and copies[i] < 2, "edge orientation")
                copies[i] += 1
                ids.append(i)
            orientation = np.ones(size)
            orientation[:k] = [s for _, s in ports[:k]]
            stars.append(Star(np.array(ids), orientation, b.lap, k))
    return System(tuple(index), np.array(signs), np.array(copies), stars)


def side(lap, k, tau):
    """Approximate the full inverse by a scalar return factor after two side solves."""
    a, d = lap[:k, :k], lap[k:, k:]
    w = -lap[k:, :k]
    u = np.linalg.inv(np.eye(k) + tau * a)
    v = np.linalg.inv(np.eye(len(d)) + tau * d)
    k0 = v @ w @ u
    y = tau**2 * (k0 @ w.T)
    rho = np.sum(y * y.T) / np.trace(y) if w.any() else 0
    check(0 <= rho < 1, "Schur moment")
    q = k0 / (1 - rho)
    result = np.empty_like(lap)
    result[:k, :k] = u + tau**2 * (u @ w.T @ q)
    result[k:, k:] = v + tau**2 * (q @ w.T @ v)
    result[k:, :k] = tau * q
    result[:k, k:] = result[k:, :k].T
    return result, k0


def operators(system, tau=1.0, audit=None):
    """Return six edge operators. Compress each star without forming H or R."""
    check(np.isfinite(tau) and tau > 0, "positive scale")
    n = len(system.edges)
    result = {k: np.zeros((n, n)) for k in BLOCKS}
    for star in system.stars:
        ids, lap, k = star.ids, star.lap, star.split
        weights = star.orientation / np.sqrt(system.copies[ids])
        factors = np.outer(weights, weights)
        ix = np.ix_(ids, ids)
        approx, k0 = side(lap, k, tau)
        local = np.linalg.inv(np.eye(len(lap)) + tau * lap)
        result["path"][ix] -= factors * lap
        result["first"][ix] += factors * (lap @ lap)
        result["side"][ix] += factors * approx
        result["local"][ix] += factors * local
        if audit is not None:
            q = local[k:, :k] / tau
            audit["rank_one"] += int(np.linalg.matrix_rank(k0) == 1)
            audit["cross_energy"] += np.sum(q**2)
            audit["cross_error"] += np.sum((q - approx[k:, :k] / tau) ** 2)
            audit["unscaled_error"] += np.sum((q - k0) ** 2)
    c = -result["path"]
    result["correction"] = result["first"] - c @ c
    result["shared"] = np.linalg.inv(np.eye(n) + tau * c)
    return result


def responses(stages, kind):
    """Distinct-edge paths from old or current sources to current targets.

    Contract as e_source' Q e_target. Source incidences use +1, target
    incidences use the transported sign. The diagonal edge term and pairs
    with identical contact names are excluded from every operator equally.
    """
    arcs = [fg.adjacency(s.f, kind == "directed") for s in stages]
    system = assemble(stages, arcs)
    n = len(stages[-1].names)
    out = np.zeros((len(BLOCKS), 2, n, n))
    if not system.edges:
        return out
    start = np.zeros((2, n, len(system.edges)))
    end = np.zeros((len(system.edges), n))
    index = stages[-1].index
    for j, ((p, x), (q, y)) in enumerate(system.edges):
        if x in index:
            start[p, index[x], j] = 1
        if q == 1 and y in index:
            end[j, index[y]] = system.signs[j]
    for i, q in enumerate(operators(system).values()):
        np.fill_diagonal(q, 0)
        out[i] = start @ q @ end
    diagonal = np.arange(n)
    out[:, :, diagonal, diagonal] = 0
    return out


def _readout(matrices, now, marks, active):
    # With one target, read both its roles. A pair is defined only when
    # both rights are available under the very same parent key.
    x, y = marks[0], marks[-1]
    out = np.zeros(matrices.shape[:3] + (3,))
    if x in active:
        i = now.index[x]
        out[..., 0] = matrices[..., i, :].sum(axis=-1)
    if y in active:
        j = now.index[y]
        out[..., 1] = matrices[..., :, j].sum(axis=-1)
    if x != y and x in active and y in active:
        out[..., 2] = matrices[..., i, j]
    return out


def _response(stages):
    return np.stack([responses(stages, kind) for kind in GRAPHS], axis=1)


def features(row, x, prefix, offers):
    """Return (11, k) arrays in forecast.IDS order with NAMES column labels.

    prefix and offers contain the actual decoded rg.Literal objects. Each
    top label defines a separate physical graph. The named-only control
    shares a single pair of snapshots across all packages.
    """
    items = {i["id"]: i for i in row["candidates"]}
    check(len(row["stages"]) == 3 and set(items) == set(forecast.ALL), "menu")
    stages = [fg.snapshot(s) for s in row["stages"][-2:]]
    now = stages[-1]
    folded = _response(stages)
    prefixes = [[prefix[i] for i in s["input"]] for s in row["stages"][-2:]]
    oracle = rg.Oracle(x)
    prior = [oracle.chart(trees) for trees in prefixes]
    result = []
    for action in forecast.IDS:
        item = items[action]
        marks = item["installed"]
        check(1 <= len(marks) <= 2 and set(marks) <= set(now.names), "eligibility")
        control = _readout(folded, now, marks, set(marks))
        physical = np.zeros_like(control)
        installed = set()
        quote = prior[-1]
        for key, donor_mask in rg.pool(offers[action]).items():
            active = {
                z
                for z in marks
                if oracle.labels[z][0] == key[0]
                and donor_mask & rg.code(*oracle.labels[z])
            }
            check(active and not installed.intersection(active), "donor rights")
            installed.update(active)
            menu = [
                z
                for z in now.names
                if oracle.labels[z][0] == key[0] and (z not in marks or z in active)
            ]
            # Use identical context and prospective package at both stages.
            pair = []
            for old, base in zip(prefixes, prior, strict=True):
                snap, price = oracle.stage(old, key, donor_mask, active, menu, base)
                pair.append(snap)
            quote = min(quote, price)
            physical += _readout(_response(pair), pair[-1], marks, active)
        check(installed == set(marks), "missing right")
        check(
            quote == item["physical"]["after"]
            and prior[-1] == item["physical"]["before"],
            "physical quote",
        )
        result.append(np.stack([physical, control], axis=1))
    a = np.array(result).reshape(len(forecast.IDS), len(BLOCKS), -1)
    check(np.isfinite(a).all(), "non-finite response")
    a[np.abs(a) < 1e-12] = 0
    return {key: a[:, i] for i, key in enumerate(BLOCKS)}


def _window(stages, kind):
    arcs = [fg.adjacency(s.f, kind == "directed") for s in stages]
    system = assemble(stages, arcs)
    meter = Counter()
    q = operators(system, audit=meter)
    local, shared = q["local"], q["shared"]
    difference = local - shared
    mask = np.ones_like(local, bool)
    for star in system.stars:
        mask[np.ix_(star.ids, star.ids)] = False
    if len(difference):
        check(np.linalg.eigvalsh(difference)[0] > -1e-10, "Jensen gap")
    return {
        "edges": len(system.edges),
        "stars": len(system.stars),
        "copies": int(np.sum(system.copies == 2)),
        "correction": np.linalg.norm(q["correction"]),
        "difference": np.linalg.norm(difference),
        "cross": np.linalg.norm(shared[mask]),
        "shared_energy": np.sum(shared**2),
        **{
            name: meter[name]
            for name in ("rank_one", "cross_energy", "cross_error", "unscaled_error")
        },
    }


def windows(path):
    """Match the two earlier windows exactly, excluding pilots and all labels."""
    rows = []
    summary = {}
    for line in path.read_text().splitlines():
        record = json.loads(line)
        if record["split"] != "test":
            continue
        for t in (1, 2):
            stages = [fg.snapshot(s) for s in record["stages"][t - 1 : t + 1]]
            for kind in GRAPHS:
                values = _window(stages, kind)
                rows.append(dict(case=record["case"], t=t, kind=kind, **values))
    for kind in GRAPHS:
        group = [r for r in rows if r["kind"] == kind]
        summary[kind] = {
            "windows": len(group),
            "max_edges": max(r["edges"] for r in group),
            **{k: sum(r[k] for r in group) for k in ("edges", "stars", "rank_one")},
            **{
                k + "_windows": sum(int(r[k] > 1e-10) for r in group)
                for k in ("edges", "copies", "correction", "difference", "cross")
            },
            **{
                k + "_fraction": sum(r[k] ** 2 for r in group)
                / sum(r["shared_energy"] for r in group)
                for k in ("difference", "cross")
            },
            **{
                k + "_fraction": sum(r[k] for r in group)
                / sum(r["cross_energy"] for r in group)
                for k in ("cross_error", "unscaled_error")
            },
        }
    return rows, summary


def offer_inputs(row, directory, seed):
    """Read the four observed inputs and current offers only."""
    x = rg.ft.data(f"literal-{seed}/{row['case']}")

    def read(paths):
        return [rg.literal((directory / f).read_bytes(), x) for f in paths]

    return (
        x,
        read(row["prefix"]),
        {item["id"]: read(item["paths"]) for item in row["candidates"]},
    )


def coverage(path, seed):
    """Price validation and coverage. No training or outcomes."""
    rows = []
    for line in path.read_text().splitlines():
        row = json.loads(line)
        blocks = features(row, *offer_inputs(row, path.parent, seed))
        prices = {i["id"]: i["physical"] for i in row["candidates"]}
        for t, context in enumerate(CONTEXTS):
            group = {k: np.split(values, 2, axis=1)[t] for k, values in blocks.items()}
            for i, action in enumerate(forecast.IDS):
                now = prices[action]
                l, g = group["local"][i], group["shared"][i]
                rows.append(
                    {
                        "case": row["case"],
                        "action": action,
                        "context": context,
                        "flat": int(now["before"] == now["after"]),
                        **{k: np.linalg.norm(z[i]) for k, z in group.items()},
                        "change": np.linalg.norm(l - g),
                        "new_channels": int(np.count_nonzero((l == 0) & (g != 0))),
                        "side_error": np.linalg.norm(group["side"][i] - l),
                    }
                )
    summary = {}
    for context in CONTEXTS:
        for flat in (False, True):
            group = [r for r in rows if r["context"] == context and r["flat"] == flat]
            summary[context + ("_flat" if flat else "_gain")] = {
                "actions": len(group),
                **{
                    k: sum(int(r[k] > 1e-10) for r in group)
                    for k in (*BLOCKS, "change", "new_channels")
                },
                "any_change_founders": len(
                    {r["case"] for r in group if r["change"] > 1e-10}
                ),
                "side_error_fraction": sum(r["side_error"] ** 2 for r in group)
                / sum(r["local"] ** 2 for r in group)
                if any(r["local"] for r in group)
                else None,
            }
    return rows, summary


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("study", choices=("windows", "offers"))
    parser.add_argument("source", type=Path)
    parser.add_argument("out", type=Path)
    parser.add_argument("--seed", type=int)
    args = parser.parse_args()
    check((args.study == "offers") == (args.seed is not None), "seed for offers only")
    start = time.process_time()
    if args.study == "windows":
        rows, summary = windows(args.source)
    else:
        rows, summary = coverage(args.source, args.seed)
    args.out.mkdir(exist_ok=True, parents=True)
    (args.out / "rows.tsv").write_bytes(fg.table(rows))
    (args.out / "summary.json").write_bytes(
        fg.encoded(
            {
                "source": fg.digest(args.source.read_bytes()),
                "seed": args.seed,
                "tau": 1,
                "summary": summary,
            }
        )
    )
    print(f"{len(rows)} rows, {time.process_time() - start:.3f}s CPU")


if __name__ == "__main__":
    main()
