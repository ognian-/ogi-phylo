"""Public prefix only. Build signed production events and site response geometry."""

import itertools
from pathlib import Path
from unittest.mock import patch

import numpy as np
import repairs_rights as old
from frontier_actions import digest, ledger, require
from futures_tail_fit import FIELDS, features
from futures_tail_paths import neighbors, packed, snapshot
from reversals_panel_start import SEED, inputs


def alignment(seed, case, multi):
    if seed == SEED:
        return inputs(case, multi)
    with patch.object(old, "SEED", seed):
        return old.inputs(case, multi)


def greedy(tree, price):
    result = [tree]
    for _ in range(4):
        p, v = min(((price(v), v) for v in neighbors(tree)), key=lambda a: a[0])
        if p < price(tree):
            tree = v
        result.append(tree)
    return result


def prefix(folder, x, files):
    """No root ledger, outcome table, proof, or subsequent search directory."""
    memo = {}
    basis = []
    pins = []

    def load(path):
        if path not in memo:
            t, obs, literal = snapshot(path)
            if not basis:
                basis.append(obs)
            require(
                obs == basis[0] and literal == price(t),
                "observation or local price mismatch",
            )
            memo[path] = t
            files.append(path)
        pins.append(digest(path))
        return memo[path]

    price = packed(x)
    run = folder / "run"
    admission = run / "grammar-000001/witness.pb"
    if not admission.exists():
        admission = run / "grammar-000000/witness.pb"
    chart = [load(admission)]
    pair = []
    paths = []
    for i in range(2):
        tree = load(run / f"cursor-{i:06d}.pb")
        path = [tree]
        seq = []
        directory = run / f"search-{i:06d}"
        events = ledger(directory)
        files.append(directory / "LEDGER.jsonl")
        moves = [e for e in events if e["event"] == "cursor"]
        jobs = [e for e in events if e["event"] == "enrichment-job"]
        require(0 < len(moves) == len(jobs) <= 2, "not a paid probe")
        for a, b in zip(moves, jobs, strict=True):
            target = Path(a["path"])
            require(
                a["index"] == i
                and a["before"] == b["input_TOTAL"] == price(tree)
                and (
                    target.parent == directory or target == run / f"cursor-{i:06d}.pb"
                ),
                "cursor evidence",
            )
            tree = load(target)
            require(price(tree) == a["after"] <= a["before"], "wrong local update")
            path.append(tree)
            seq.append([a["before"] - a["after"], *(b.get(f, 0) for f in FIELDS[1:])])
        if len(seq) == 1:
            path.append(tree)
        pair.append((price(tree), seq))
        chart.append(load(directory / "witness.pb"))
        paths.append(path[:-1] + greedy(tree, price))
    return pair, paths, chart, pins, price


def state_function(x):
    """Each production is its exact bipartition of children on this alignment."""
    tips = {s: 1 << i for i, s in enumerate(sorted(x["leaves"]))}

    def values(seq):
        return np.left_shift(
            np.uint8(1), np.fromiter(("ACGT".index(v) for v in seq), dtype=np.uint8)
        )

    bases = {s: values(x["leaves"][s]) for s in tips}
    ref = values(x["reference"])

    def observe(t):
        result = {}

        def join(a, b, m, n):
            shared = m & n
            result[min(a, b), max(a, b)] = shared == 0
            return a | b, np.where(shared, shared, m | n)

        def walk(v):
            if isinstance(v, str):
                return tips[v], bases[v]
            (a, m), (b, n) = map(walk, v)
            return join(a, b, m, n)

        a, m = walk(t)
        require(a == sum(tips.values()), "missing tips")
        join(0, a, ref, m)
        return result

    return observe


def events(histories):
    """Birth, loss and persistent relation bands for each edge in time."""
    prod = {}
    ix = []
    site = []
    direct = [[], []]
    count = 0
    for side, seq in enumerate(histories):
        for t, (a, b) in enumerate(itertools.pairwise(seq)):
            if side < 2:
                other = histories[1 - side][t + 1]
                witness = histories[2][min(side + 1, 2)] if t < 2 else histories[2][-1]
                displaced = a.keys() - b.keys()
                introduced = b.keys() - a.keys()
                reused = a.keys() & b.keys()
                direct[side].append(
                    [
                        len(introduced),
                        len(displaced),
                        len(reused),
                        len(introduced & other.keys()),
                        len(introduced & witness.keys()),
                        len(displaced & witness.keys()),
                        len(reused & other.keys()),
                        len(reused & witness.keys()),
                        sum((a[k] != b[k]).any() for k in reused),
                        sum(a[k].sum() for k in displaced),
                        sum(b[k].sum() for k in introduced),
                    ]
                )
            for p in sorted(a.keys() | b.keys()):
                role = 0 if p not in a else 1 if p not in b else 2
                idp = prod.setdefault(p, len(prod))
                row = 3 * count + role
                # One physical join can persist while its optimal Fitch mask changes.
                for source, sign in ((a, 1), (b, -1)):
                    if p in source:
                        ix.append((row, idp, sign))
                        site.append(source[p])
            count += 1
    require(count == 14, "temporal dimension")
    return np.asarray(ix), np.asarray(site), np.asarray(direct, dtype=float)


def grams(histories):
    """Inner products of time-indexed incidence without enumerating site pairs."""
    ix, site, direct = events(histories)
    n = 42
    prod = np.zeros((n, ix[:, 1].max() + 1))
    # Reuse is unsigned for structural incidence, signed for response accounting.
    take = (ix[:, 0] % 3 != 2) | (ix[:, 2] == 1)
    prod[ix[take, 0], ix[take, 1]] = ix[take, 2]
    single = np.zeros((n, site.shape[1]))
    for row in range(n):
        pos = ix[:, 0] == row
        single[row] = ix[pos, 2].astype(float) @ site[pos]
    # Drop unchanged terms and sites with no eligible pair. Factors are binary.
    nonempty = site.sum(1) > 1
    v = site[nonempty].astype(float)
    cols = ix[nonempty]
    incidence = np.zeros((n, len(v)))
    incidence[cols[:, 0], np.arange(len(v))] = cols[:, 2]
    dot = v @ v.T
    pair = incidence @ (dot * (dot - 1) * 0.5) @ incidence.T
    return [prod @ prod.T, single @ single.T, pair], direct, single


def normalize(m):
    scale = 1 / np.sqrt(np.diag(m) + 1.0)
    return m * scale[:, None] * scale[None, :]


def arrow():
    """Fixed causal attenuation along each branch and along shared chart updates."""
    u = np.eye(42)
    for begin, length in ((0, 6), (18, 6), (36, 2)):
        for t in range(length):
            for d in range(1, t + 1):
                for role in range(3):
                    u[begin + 3 * t + role, begin + 3 * (t - d) + role] = 0.6**d
    return u


def reversal():
    """Reverse snapshots and swap gain/loss production strata."""
    perm = []
    for base, num in ((0, 6), (18, 6), (36, 2)):
        for t in reversed(range(num)):
            perm.extend(base + 3 * t + i for i in (1, 0, 2))
    return np.asarray(perm)


def operator(parts):
    # Reversing all signed responses changes both signs and leaves a permuted Gram.
    raw = np.mean([normalize(p) for p in parts], axis=0)
    u = arrow()
    g = normalize(u @ raw @ u.T)
    vals, vecs = np.linalg.eigh((g + g.T) * 0.5)
    vals = np.maximum(vals, 0)
    return (vecs * (vals / (vals + 0.35))) @ vecs.T


def readout(s):
    """Compare local paths with each other and the same paid chart history."""

    def side(k):
        a = np.arange(18) + 18 * k
        b = np.arange(18) + 18 * (1 - k)
        c = np.arange(36, 42)
        own = s[np.ix_(a, a)]
        cross = s[np.ix_(a, b)]
        chart = s[np.ix_(a, c)]
        # Period-specific weights over probe, first responses and later continuation.
        bins = np.zeros((9, 18))
        for t in range(6):
            for role in range(3):
                bins[(t // 2) * 3 + role, t * 3 + role] = 0.4 if t % 2 == 0 else 0.6
        pooled = bins @ own @ bins.T
        return np.concatenate(
            [
                pooled[np.triu_indices(9)],
                (bins @ cross @ bins.T).ravel(),
                (bins @ chart).ravel(),
            ]
        )

    return side(0) - side(1)


def make(folder, seed, group, case, files):
    x = alignment(seed, case, group == "multi")
    pair, paths, chart, pins, price = prefix(folder, x, files)
    inventory = state_function(x)
    histories = [[inventory(t) for t in trees] for trees in (*paths, chart)]
    totals = [[price(t) for t in trees] for trees in (*paths, chart)]
    parts, direct, single = grams(histories)
    literal = [a - b for row in totals for a, b in itertools.pairwise(row)]
    require(
        np.array_equal(np.asarray(literal), single.reshape(14, 3, -1).sum((1, 2))),
        "event conservation",
    )
    static = features(pair)
    if static is None:
        static = np.zeros(11)
        static[0] = pair[0][0] - pair[1][0]
    gaps = np.subtract(*totals[:2])
    signed = direct[0] - direct[1]
    direct_features = np.r_[static[:3], gaps[3:], signed[:2].sum(0), signed[2:].sum(0)]
    rev = reversal()
    features_by = {
        "counts": direct_features,
        "time": readout(operator(parts)),
        "reverse": readout(operator([g[np.ix_(rev, rev)] for g in parts])),
        "single": readout(operator(parts[:2])),
        "structure": readout(operator(parts[:1])),
        "pair": readout(operator(parts[2:])),
    }
    return {
        "group": group,
        "case": case,
        "seed": seed,
        "gap": int(gaps[2]),
        "greedy": int(gaps[-1]),
        "prices": totals,
        "features": {k: x.tolist() for k, x in features_by.items()},
        "pins": pins,
        "pair": [list(q) for q in pair],
        "complete": int(all(len(q[1]) == 2 for q in pair)),
    }
