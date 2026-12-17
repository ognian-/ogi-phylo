"""Generate and freeze d10 projections using only legacy challenges and paid leaves."""

import argparse
import itertools
import json
import time
from collections import Counter
from pathlib import Path

import numpy as np
from active_parity_project import incidence, query
from alternatives_dual_data import load, old, p0
from construct_records_bank import decode
from construct_records_bank import load as load_wire
from foundry_face import digest, require
from preserve_growth_frontier import sparse

POLICIES = ("direct", "minimax", "spectral", "shuffle")
SEED = 872019
SITES = 667


def save(path, obj):
    path.write_text(json.dumps(obj, separators=(",", ":")) + "\n")


def layers(root):
    """Integer survivors in one family and fractional branch prices in another."""
    frames = []
    weight = []
    for parent, names in [
        (
            "growth",
            [
                "cap-r0.points",
                "mult2.points",
                "join.points",
                "join3.points",
                "final.points",
                "direct.point",
                "target4.point",
            ],
        ),
        ("branch", ["u6", "u6-6-391632", "join", "target4", "direct", "meta", "push0"]),
    ]:
        for tag in names:
            path = old(root) / parent / tag
            arr = (
                decode(path.read_bytes(), b"POINTS2")
                if parent == "growth"
                else np.load(path.with_suffix(".npz"))["x"]
            )
            n = min(len(arr), 14)
            if not n:
                continue
            frames.extend(arr[np.linspace(0, len(arr) - 1, n, dtype=int), :SITES])
            weight.extend([1 / n] * n)
    return np.array(frames), np.array(weight) / sum(weight)


def pays(root):
    result = Counter()
    for name in ["u6", "u6-all"]:
        p = old(root) / "branch" / name
        b = load_wire(p / "bank.txt")
        count = Counter()
        for line in (p / "proof.txt").read_text().splitlines():
            if "kind=leaf " in line:
                count.update(
                    int(q.split(":")[0]) for q in line.split(" terms=")[1].split(",")
                )
        for i, k in count.items():
            row = b.rows.getrow(i)
            if len(row.data) and max(row.indices) < SITES and np.all(row.data == 1):
                result[tuple(map(int, row.indices))] += k
    return result


def bonus(keys, history):
    """Co-incidence on earlier payments, across trees whose row IDs differ."""
    v = incidence(list(history), SITES)
    scale = np.array(list(history.values()), float)
    c = (v.T @ v.multiply(scale[:, None])).toarray()
    diag = np.sqrt(np.maximum(c.diagonal(), 1))
    c /= diag[:, None] * diag[None, :]
    np.fill_diagonal(c, 0)
    out = np.array([np.sum(c[np.ix_(r, r)]) / (len(r) * (len(r) - 1)) for r in keys])
    return out


def modes(history, current, w):
    """Residualize recent deficits before learning the shared violation basis."""
    X = np.column_stack([np.ones(len(current)), np.clip(current, -2, 1)])
    fit = np.linalg.lstsq(X, history, rcond=1e-10)[0]
    residual = (history - X @ fit) * np.sqrt(w)
    vals, vec = np.linalg.eigh(residual.T @ residual)
    cut = np.flatnonzero(vals > 1e-9)[-16:]
    if not len(cut):
        return np.zeros((len(history), 1))
    # Equalization is regularized to avoid amplifying near-constant effects.
    z = (residual @ vec[:, cut]) / np.sqrt(vals[cut] + vals[-1] * 0.02)
    return z / np.sqrt(np.mean(np.sum(z * z, axis=1)) + 1e-12)


def rank(current, history, w, co, count):
    """Compare four equal-cardinality nominations on the identical row set."""
    n = len(current)
    require(history.shape == (n, len(w)) and len(co) == n and n > 0, "rank dimensions")
    count = min(n, count)
    current = np.round(current, 7)
    contact = np.clip(current, -2, 1)
    direct = (
        current.max(axis=1)
        + 0.15 * contact[:, :2].max(axis=1)
        + 0.08 * contact[:, :2].mean(axis=1)
        + 0.04 * contact[:, 2]
    )
    # Historical responses saturate one unit on either side of contact.
    response = np.clip(history, -1, 1)
    z = modes(response, current, w)
    shuffled = z[np.random.default_rng(SEED).permutation(n)]
    choices = {}
    for name in POLICIES:
        if name == "direct":
            choices[name] = np.argsort(-direct, kind="stable")[:count]
            continue
        feat = z if name == "spectral" else shuffled
        alive = np.ones(n, bool)
        q = np.zeros(len(w))
        selected = []
        cov = np.eye(feat.shape[1])
        for k in range(count):
            if name == "minimax":
                p = w * np.exp(-(q - q.min()) / np.sqrt(1 + k))
                adjust = 0.25 * response @ (p / p.sum())
            else:
                gain = np.log1p(np.sum((feat @ cov) * feat, axis=1))
                adjust = 0.16 * gain
            score = direct + 0.12 * co + adjust
            score[~alive] = -np.inf
            j = int(np.argmax(score))
            alive[j] = False
            selected.append(j)
            q += response[j]
            if name != "minimax":
                v = cov @ feat[j]
                cov -= np.outer(v, v) / (1 + feat[j] @ v)
        choices[name] = np.array(selected, dtype=int)
    return choices


def order(keys, debit, inputs, n):
    pts, hist, w, proof = inputs
    a = incidence(keys, SITES)
    cur = debit[:, None] - a @ pts.T
    gap = debit[:, None] - a @ hist.T
    co = bonus(keys, proof)
    return rank(cur, gap, w, co, n), cur


def data(root, folder):
    s = np.load(folder / "state.npz")
    pts = np.vstack([p0(root), s["x"]])[:, :SITES]
    h, w = layers(root)
    return (pts, h, w, pays(root)), s


def parents(b, inputs, s, count):
    a = b.rows
    use = (
        (np.minimum.reduceat(a.data, a.indptr[:-1]) == 1)
        & (np.maximum.reduceat(a.data, a.indptr[:-1]) == 1)
        & (np.maximum.reduceat(a.indices, a.indptr[:-1]) < SITES)
        & (np.diff(a.indptr) <= 32)
        & (np.diff(a.indptr) >= 2)
    )
    a.sort_indices()
    known = {
        a.indices[a.indptr[j] : a.indptr[j + 1]].astype(np.int32).tobytes()
        for j in np.flatnonzero(use)
    }
    pts = inputs[0]
    gap = b.rhs[:, None] - a[:, :SITES] @ pts.T
    pay = np.zeros(len(use), bool)
    pay[s["paid"]] = True
    ids = np.flatnonzero(
        use & (np.diff(a.indptr) >= 8) & (gap[:, :2].max(axis=1) >= -0.1)
    )
    rng = np.random.default_rng(SEED)
    hot = ids[(gap[ids, 2] > -0.05)]
    use_ids = np.unique(
        np.r_[
            rng.choice(ids, 3200, replace=False),
            rng.choice(hot, 4800, replace=False),
            np.flatnonzero(use & pay & (np.diff(a.indptr) >= 8)),
        ]
    )
    rng.shuffle(use_ids)
    keys = [tuple(map(int, a.indices[a.indptr[j] : a.indptr[j + 1]])) for j in use_ids]
    picks, _cur = order(keys, b.rhs[use_ids], inputs, count)
    return known, {k: [keys[i] for i in v] for k, v in picks.items()}, len(keys)


def representatives(raw):
    return [
        j
        for j, c in enumerate(raw)
        if len(c) - np.max(np.bincount(c)) > max(c)
        and not any(np.array_equal(c, q) for q in raw[:j])
    ]


def price(folder, s, keys):
    est = sparse(folder / "prices.so", s["raw"], keys)
    a = incidence(keys, SITES)
    base = a @ s["raw"].max(axis=1)
    return est[:, 0] - 1 + np.maximum(est[:, 2], est[:, 3]) - base, est[:, 4], a, base


def grow(root, folder, inputs, s, rows, known, reps, rounds=5):
    """Regrow incomplete supports with the same perturbation schedule per arm."""
    pts = inputs[0]
    rng = np.random.default_rng(SEED + 1)
    counts = Counter()
    offers = {}
    flags = {}
    for rnd in range(rounds):
        cuts = [2, 4, 6, 3, 5][rnd]
        partial = [
            tuple(sorted(rng.choice(row, len(row) - cuts, replace=False).tolist()))
            for row in rows
        ]
        for stage in range(cuts):
            keys = []
            offsets = [0]
            for row in partial:
                keys.extend(tuple(sorted((*row, j))) for j in reps if j not in row)
                offsets.append(len(keys))
            if not keys:
                break
            debit, flag, a, base = price(folder, s, keys)
            counts["metric"] += len(keys)
            gaps = debit[:, None] - a @ pts.T
            on = gaps.max(axis=1)
            use = np.flatnonzero((debit > 0) & (on + flag >= -1e-8))
            for i in use:
                key = keys[i]
                if np.asarray(key, np.int32).tobytes() in known:
                    continue
                if on[i] >= -1e-8:
                    offers[key] = int(debit[i])
                if flag[i]:
                    flags[key] = (float(on[i]), int(base[i]))
            # Alternate target and robust re-growth, retaining ties for ranking.
            k = rnd % 3
            score = (
                0.6 * gaps[:, k]
                + 0.4 * on
                + flag * 0.8
                + rng.random(len(keys)) * (0.6 if stage == cuts - 1 else 1.3)
            )
            partial = [
                keys[x + int(np.argmax(score[x:y]))]
                for x, y in itertools.pairwise(offsets)
            ]
    check = sorted(flags, key=lambda r: -flags[r][0])[:900]
    if check:
        out = query(
            root / "atg-active.yHXtlBEJ/parity/retest-follow/network",
            s["raw"],
            check,
            5_000_000,
        )
        for k, rec in zip(check, out, strict=True):
            actual = int(rec[2]) - flags[k][1]
            if actual > 0 and actual >= min(pts[:, list(k)].sum(axis=1)) - 1e-8:
                offers[k] = max(actual, offers.get(k, 0))
    counts.update({"queries": len(check), "distinct": len(offers)})
    return offers, dict(counts)


def run(root, folder, count):
    t = time.process_time()
    b = load(folder)
    inputs, s = data(root, folder)
    known, seeds, n = parents(b, inputs, s, count)
    del b
    reps = representatives(s["raw"])
    save(folder / "seeds.json", seeds)
    report = {
        "parents": n,
        "count": count,
        "choices": len(reps),
        "setup": time.process_time() - t,
        "source": digest(Path(__file__)),
    }
    print("start", report, flush=True)
    for label, rows in seeds.items():
        t = time.process_time()
        offers, trial = grow(root, folder, inputs, s, rows, known, reps)
        if offers:
            gap = (
                np.array(list(offers.values()))[:, None]
                - incidence(list(offers), SITES) @ inputs[0].T
            )
            trial["violations"] = (gap > 1e-7).sum(axis=0).tolist()
        trial["cpu"] = time.process_time() - t
        print(label, trial, flush=True)
        save(folder / (label + "-offers.json"), list(offers.items()))
        report[label] = trial
        save(folder / "grow.json", report)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("folder", type=Path)
    p.add_argument("--root", type=Path, default=Path("../ogi-phylo-results"))
    p.add_argument("--count", type=int, default=64)
    a = p.parse_args()
    run(a.root, a.folder, a.count)
