"""Exploratory one-hot rank on overlapping projection triples, without proof credit."""

import argparse
import itertools
from collections import Counter, defaultdict
from pathlib import Path

import active_parity as ap
import numpy as np
import reach_records as rr
from bundles_integer_audit import replay
from construct_records import encode
from construct_records_bank import Bank, decode
from cursors_dual_search import expand
from memory_parity_merge import require
from response_proof import audit
from scipy import sparse


def nullity(labels):
    distinct = set(labels)
    basis = {}
    for v in distinct:
        while v:
            k = v.bit_length()
            if k not in basis:
                basis[k] = v
                break
            v ^= basis[k]
    return len(distinct) - len(basis)


def refit(root, sites, excess, rank, best):
    """Compare on the 993,396-row relaxation, before adding the two square cuts."""
    data = np.load(root / "growth/deeper.npz")
    bank = Bank(
        667, 375, sparse.load_npz(root / "growth/deeper.csr.npz"), data["B"], {}
    )
    n = len(bank.rhs)
    require(n == 993396, "deeper roster")
    replacements = decode((root / "branch/transfers.points").read_bytes(), b"POINTS2")
    require((bank.verify(replacements) == 627).all(), "replacement panel")

    def row(keys, bonus):
        return sorted(j for k in keys for j in sites[k]), sum(
            excess[k] for k in keys
        ) + bonus

    premises = [row([k], 0) for k in sorted({i for t in rank for i in t})]
    pair_rows = [row(k, v) for k, v in rank.items() if v]
    triple_rows = [row([i, j, k], r) for _, i, j, k, r, _ in best]
    b = expand(bank, premises + pair_rows + triple_rows)
    start = n + len(premises) + len(pair_rows)
    for label, region in [
        ("pairs and premises", slice(n, start)),
        ("triples", slice(start, None)),
    ]:
        misses = (b.rows[region] @ replacements.T < b.rhs[region, None]).sum(axis=0)
        print(label, "violated rows per replacement", misses.tolist(), flush=True)
    delta = b.rhs - b.rows @ data["x"]
    require(max(delta[:start]) < 1e-6, "pre-triple violation")
    active = np.r_[data["active"][data["y"] > 1e-9], np.flatnonzero(delta > 1e-6)]
    v, x, y, act = ap.restore(b, b.rows, b.rhs, active)
    require(min(y) >= -1e-6 and abs(v - b.base - b.rhs[act] @ y) < 1e-5, "fit")
    print(
        "triple refit",
        float(v),
        "paid",
        int(np.sum((act >= start) & (y > 1e-9))),
        "largest violation",
        float(max(b.rhs - b.rows @ x)),
    )


def check_pairs(root, sites, excess, rank, out):
    """Append only violated ordinary pairs to the already checked quartet proof."""
    points = decode((root / "branch/transfers.points").read_bytes(), b"POINTS2")[
        :, :667
    ]
    sizes = {
        k: points[:, sites[k]].sum(axis=1) - excess[k]
        for k in {v for pair in rank for v in pair}
    }
    require(all(min(a) >= 0 for a in sizes.values()), "violated single premise")
    items = []
    for (i, j), r in rank.items():
        hits = np.flatnonzero(sizes[i] + sizes[j] < r).tolist()
        if hits:
            items.append((i, j, r, hits))
    require(items, "no violated pair")
    base = root / "growth/quartet"
    lines = (base / "proof.txt").read_text().splitlines(True)
    require(
        " kind=g " in lines[-2] and lines[-1].startswith("topology_certify_end S "),
        "rounded tail",
    )
    pos = int(lines[-2].split(" ordinal=")[1].split()[0])
    lines[-2] = lines[-2].replace(f"ordinal={pos} ", f"ordinal={pos + len(items)} ")
    lines[1] = lines[1].replace(
        f"hybrid_rows={pos + 1} ", f"hybrid_rows={pos + 1 + len(items)} "
    )
    lines[-2:-2] = [
        f"topology_certify_hybrid S ordinal={pos + n} kind=r index={r} n=0 d=1 terms={i}:{j}\n"
        for n, (i, j, r, _) in enumerate(items)
    ]
    out.mkdir()
    (out / "proof.txt").write_text("".join(lines))
    for name in ("source.pb", "verify.l3"):
        (out / name).write_bytes((base / name).read_bytes())
    report = replay(out, root / "release/final-install/bin/larch3")
    require(
        audit(out / "source.pb", out / "proof.txt")["lower"]
        == int(report["receipt"]["lower_bound"])
        == 627,
        "pair replay",
    )
    (out / "replay.json").write_bytes(encode(dict(report, pairs=items)))
    print(
        len(items),
        "checked pairs excluding",
        sorted({h for *_, hits in items for h in hits}),
    )


def run(root, deeper=False, pairs=None):
    source = root / "growth" / ("deeper-627" if deeper else "joined-626") / "proof.txt"
    x = np.load(root / "growth" / ("deeper.npz" if deeper else "current.npz"))["x"][
        :667
    ]
    q = (
        decode((root / "branch/s627.point").read_bytes(), b"POINTS2")[0, :667]
        if deeper
        else None
    )
    raw = np.array(
        rr.columns(*rr.data(ap.inputs(root.parent) / "source.pb")), dtype=np.uint8
    )
    sites = defaultdict(list)
    excess = {}
    weighted = set()
    used = set()
    for line in source.read_text().splitlines():
        if line.startswith("topology_certify_weight_row "):
            z = dict(t.split("=") for t in line.split()[2:])
            if int(z["kind"]) == 0 and z["denominator"] == "1":
                excess[int(z["ordinal"])] = int(z["numerator"])
        if line.startswith("topology_certify_weight_site "):
            z = dict(t.split("=") for t in line.split()[2:])
            sites[int(z["row"])].append(int(z["site"]) - 1)
            if z["numerator"] != "1" or z["denominator"] != "1":
                weighted.add(int(z["row"]))
        if line.startswith("topology_certify_hybrid "):
            z = dict(t.split("=") for t in line.split()[2:])
            if z["kind"] == "w":
                used.add(int(z["index"]))
            if z["kind"] == "r":
                used.update(map(int, z["terms"].split(":")))
    keys = sorted(set(excess) & used)
    require(
        weighted.isdisjoint(keys) and all(excess[k] > 0 for k in keys),
        "unit projections",
    )
    print("anchors", len(keys), "lp", 375 + x.sum(), flush=True)
    labels = {
        i: np.unique(raw[sites[i]].T, axis=0, return_inverse=True)[1]
        .reshape(-1)
        .tolist()
        for i in keys
    }
    slack = {i: x[sites[i]].sum() - excess[i] for i in keys}
    require(min(slack.values()) > -1e-6, "LP violates a premise")
    require(
        raw.shape == (667, 298) and all(0 < len(sites[k]) <= 32 for k in keys),
        "input dimensions",
    )
    if deeper:
        integer = {i: int(q[sites[i]].sum()) - excess[i] for i in keys}
        require(min(integer.values()) >= 0 and 375 + q.sum() == 627, "integer point")
    rank = {}
    hits = []
    best = []
    counts = Counter()
    for i, j in itertools.combinations(keys, 2):
        a, b = labels[i], labels[j]
        rank[i, j] = nullity(
            (1 << u) | (1 << (300 + v)) for u, v in zip(a, b, strict=True)
        )
        if deeper:
            counts["lp_pairs"] += int(rank[i, j] > slack[i] + slack[j] + 1e-6)
            counts["integer_pairs"] += int(rank[i, j] > integer[i] + integer[j])
    if pairs:
        return check_pairs(root, sites, excess, rank, pairs)
    for i, j in itertools.combinations(keys, 2):
        pairs = [
            (1 << u) | (1 << (300 + v))
            for u, v in zip(labels[i], labels[j], strict=True)
        ]
        for k in keys:
            if k <= j:
                continue
            r = nullity(
                p | (1 << (600 + t)) for p, t in zip(pairs, labels[k], strict=True)
            )
            counts["total"] += 1
            if not r:
                continue
            counts["positive"] += 1
            pair = [rank[i, j], rank[i, k], rank[j, k]]
            upper = max(max(pair), sum(pair) / 2)
            if r > upper:
                counts["stronger"] += 1
                gap = r - slack[i] - slack[j] - slack[k]
                if gap > 1e-6:
                    hits.append((float(gap), i, j, k, r, pair))
                    if deeper and all(
                        rank[a, b] <= slack[a] + slack[b] + 1e-6
                        for a, b in itertools.combinations((i, j, k), 2)
                    ):
                        counts["new_lp"] += 1
                if deeper and r > integer[i] + integer[j] + integer[k]:
                    counts["integer_hits"] += 1
                    if all(
                        rank[a, b] <= integer[a] + integer[b]
                        for a, b in itertools.combinations((i, j, k), 2)
                    ):
                        counts["new_integer"] += 1
                best.append((float(gap), i, j, k, r, pair))
    print(counts, "hits", len(hits), "best", sorted(best, reverse=True)[:5], flush=True)
    if deeper:
        refit(root, sites, excess, rank, best)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("root", type=Path)
    cli.add_argument("--deeper", action="store_true")
    cli.add_argument(
        "--check-pairs",
        type=Path,
        help="verify the violated Deeper pairs in a new directory",
    )
    args = cli.parse_args()
    run(args.root, args.deeper or args.check_pairs is not None, args.check_pairs)
