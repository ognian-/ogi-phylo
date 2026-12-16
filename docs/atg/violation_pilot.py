"""One-step forecasts of which anchors to query before generating new projections."""

import argparse
import ctypes as ct
import json
from collections import Counter, defaultdict
from pathlib import Path

import numpy as np
import reach_records as rr
from scipy.sparse import csr_matrix
from scipy.stats import rankdata

# Old output is only used for a post-run equality assertion.
CASES = {
    "d2": (
        48,
        "d2closed.json",
        "dd8822b778999d6a89edb75289f6ac2c78ff1490e98ddaaaa3770f05c50a02b8",
    ),
    "d8": (29, "reproduction/candidates.json", rr.POOL),
    "d10": (
        24,
        "d10.json",
        "6cb159d8f5a41ffab8fc20a81a67b7d423f61eb8cd34ee55e09daa7d3b84aebe",
    ),
}
START = {
    "d2": "a553f1dc12c1b51a5c4fbf8b2b1c9564fb42943c23efce4d3f87ce35d16d22d8",
    "d8": rr.STAGED,
    "d10": "30de6f470fb25fa416fef1fe4131d7d584bb377e0b1c2b240b3485c6e0872def",
}


def kernel(codes, library):
    """As in reach_records.generator, also retain the initial pattern of each path."""
    groups = defaultdict(list)
    for j, key in enumerate(codes):
        groups[key].append(j)
    tips = len(codes[0])
    pats = [
        (code, ids)
        for code, ids in groups.items()
        if tips - max(Counter(code).values()) > max(code)
    ]
    n = len(pats)
    if tips > 63:
        masks = np.array([code for code, _ in pats], dtype=np.uint8)
    else:
        masks = np.array(
            [
                [sum((int(t == i) << j) for j, t in enumerate(code)) for i in range(4)]
                for code, _ in pats
            ],
            dtype=np.uint64,
        )
    output = np.zeros((n, 33), np.int32)
    core = getattr(ct.CDLL(str(library.resolve())), "wide" if tips > 63 else "grow")
    core.argtypes = [
        ct.c_int,
        ct.c_int,
        ct.c_void_p,
        ct.c_void_p,
        ct.c_uint,
        ct.c_void_p,
    ]

    def generate(point, seed):
        js = [min(ids, key=lambda j: point[j]) for _, ids in pats]
        costs = np.array([point[j] + (max(codes[j]) + 1) - 1 for j in js], dtype=float)
        k = core(
            tips, n, masks.ctypes.data, costs.ctypes.data, seed, output.ctypes.data
        )
        rr.require(0 <= k <= n, "generation failure")
        seen = set()
        for row in output[:k]:
            anchor = int(row[1])
            support = tuple(sorted(js[i] for i in row[1 : 1 + row[0]]))
            rhs = rr.debit(codes, support)
            rr.require(
                anchor not in seen and rhs > point[list(support)].sum() + 1e-8,
                "proposal error",
            )
            yield anchor, support, rhs
            seen.add(anchor)

    return n, generate


def logdet(directions, quality, order, k):
    """Greedy log det(I + sum q_i^2 f_i f_i^T). Rows have unit norm."""
    norms = np.linalg.norm(directions, axis=1, keepdims=True)
    z = quality[:, None] * directions / np.maximum(norms, 1e-10)
    cov = np.eye(z.shape[1])
    live = np.ones(len(order), dtype=bool)
    ids = []
    for _ in range(k):
        projected = z @ cov
        score = np.round(np.sum(projected * z, axis=1), 10)
        score[~live] = -1
        i = order[np.argmax(score[order])]
        ids.append(int(i))
        live[i] = False
        v = projected[i]
        cov -= np.outer(v, v) / (1 + v @ z[i])
    return ids


def choose(n, turn, points, owners, mass, seed):
    """The available actions are active pattern IDs. No current proposals are read."""
    order = np.random.default_rng(seed + turn).permutation(n)
    k = (n + 3) // 4

    def top(x):
        return list(
            map(int, order[np.argsort(-np.round(x[order], 10), kind="stable")[:k]])
        )

    # Each row has an opportunity only up to the LP on which it was
    # discovered. Accumulate response per eligible anchor attempt.
    f = sum(
        (np.pad(block, ((0, 0), (0, turn - t - 1))) for t, block in enumerate(points)),
        start=np.zeros((n, turn)),
    )
    f /= np.arange(turn, 0, -1)
    paid = owners @ mass
    paid[paid < 1e-9] = 0
    q = 1 + rankdata(np.round(paid, 10), method="average") / n
    x = f / np.maximum(np.linalg.norm(f, axis=0), 1e-10)
    u, s, _ = np.linalg.svd(x, full_matrices=False)
    # Right rotations do not affect the determinant. Shrink the common
    # modes less aggressively than exact whitening of tiny singular values.
    whitened = u * (s / np.sqrt(s * s + (s[0] / 4) ** 2 + 1e-20))
    shuffled = whitened[np.random.default_rng(seed + turn + 500).permutation(n)]
    return {
        "random": top(np.zeros(n)),
        "paid": top(paid),
        "history": top(f.sum(axis=1)),
        "direct": logdet(x, q, order, k),
        "leading": logdet(u[:, :3] * s[:3], q, order, k),
        "spectral": logdet(whitened, q, order, k),
        "shuffle": logdet(shuffled, q, order, k),
    }


def run(q, library, name, out):
    rounds, poolfile, pin = CASES[name]
    folder = q.parent / rr.SHIFT / "records" / name / "expanded"
    path = q / "records/replay/staged.txt" if name == "d8" else folder / "bank.txt"
    rr.read(path, START[name])
    bank = rr.banks.load(path)
    codes = rr.columns(*rr.data(folder / "source.pb"))
    n, price = kernel(codes, library)
    seed = 913800 + 1000 * int(name[1:])
    start = len(bank.rhs)
    historical = {}
    groups = []
    history = []
    prices = []
    records = []
    for t in range(rounds):
        value, x, weights = rr.solve(bank)
        rr.require(np.min(bank.rows @ x - bank.rhs) > -1e-6, "infeasible prefix")
        # Choose the anchor IDs before even running the generator.
        if t >= 4:
            ids = [
                (g, i, 1 / len(family))
                for i, family in enumerate(groups)
                for g in family
            ]
            r, c, v = zip(*ids, strict=True)
            selected = choose(
                n,
                t,
                history,
                csr_matrix((v, (r, c)), shape=(n, len(groups))),
                weights[start:],
                seed,
            )
        else:
            selected = {}
        prices.append(x[: bank.sites].copy())
        proposals = {}
        by_anchor = {}
        origin = defaultdict(list)
        for g, key, b in price(x, t):
            rr.require(key not in historical, "active row violated")
            proposals[key] = b
            origin[key].append(g)
            by_anchor[g] = key
        if t == 0 and name == "d8":
            # The historical initial slate also contained rows from a
            # second pricing call. Include them in all LPs but do not
            # label those extra rows as anchor outcomes at the first LP.
            p = q.parent / rr.RESUME / "bridge/d8-cap.txt"
            raw = rr.read(
                p, "9d0a3d6c509718f1509eecb3351d67c32aed730d1de7b382473454e773b0a83d"
            )
            for _, key, b in price(rr.banks.decode(raw, b"POINTS2")[0], 123):
                proposals[key] = b
        block = np.zeros((n, t + 1))
        if proposals:
            tmp = rr.extend(bank, proposals)
            new = tmp.rows[len(bank.rhs) :, : bank.sites]
            response = np.maximum(
                0,
                np.array(list(proposals.values()))[:, None] - new @ np.array(prices).T,
            )
            for i, key in enumerate(proposals):
                for g in origin[key]:
                    block[g] = response[i] / np.sqrt(len(key))
        else:
            tmp = bank
        groups.extend(origin[key] for key in proposals)
        history.append(block)
        if selected:
            # Hindsight screen, costs a full generation and is scored separately.
            order = np.random.default_rng(seed + t).permutation(n)
            selected["screen"] = list(
                map(
                    int,
                    order[np.argsort(-block[order, -1], kind="stable")[: (n + 3) // 4]],
                )
            )
        records.append(
            {
                "t": t,
                "value": value,
                "anchors": n,
                "added": len(proposals),
                "selected": selected,
                "index": {str(g): list(key) for g, key in by_anchor.items()},
            }
        )
        print(name, t, value, len(proposals), n, flush=True)
        historical.update(proposals)
        bank = tmp
    raw = rr.read(q / "records" / poolfile, pin)
    rr.require(
        list(historical.items()) == [(tuple(k), b) for k, b in json.loads(raw)],
        "different generation",
    )
    (out / f"{name}.json").write_bytes(
        rr.encode(
            {
                "turns": records,
                "final": rr.solve(bank)[0],
                "seed": seed,
                "pool_sha256": pin,
                "bank_sha256": START[name],
            }
        )
    )
    np.save(out / f"{name}.npy", np.array(prices))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("library", type=Path)
    cli.add_argument("case", choices=CASES)
    cli.add_argument("out", type=Path)
    args = cli.parse_args()
    run(args.archive.resolve(), args.library, args.case, args.out)
