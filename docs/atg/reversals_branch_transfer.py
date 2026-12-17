"""Find new survivors along a path of unit exchanges without a radius cutoff."""

from argparse import ArgumentParser
from pathlib import Path

import numpy as np
from construct_records import encode, require
from futures_branch_roster import read_layer
from reversals_branch_grade import hits, lift
from scipy import sparse
from stitches_branch import output, panel, read
from turns_branch import load


class Adjacent:
    """Supply every -i+j contact of each input, with compact necessary rows."""

    def __init__(self, A, rhs):
        self.domain = np.flatnonzero(A.getnnz(axis=0))
        self.A = A[:, self.domain].astype(np.int32)
        self.rhs = rhs.astype(np.int32)
        dense = self.A.toarray()
        self.W = len(self.domain)
        self.support = []
        for r in dense:
            self.support.append(
                [
                    int.from_bytes(np.packbits(r >= k, bitorder="little"), "little")
                    for k in range(1, int(r.max()) + 1)
                ]
            )
        self.all = (1 << self.W) - 1
        self.prune = []
        for i in range(self.W):
            self.prune.append(
                [(int(j), int(dense[j, i])) for j in np.flatnonzero(dense[:, i])]
            )

    def generate(self, pts):
        x = pts[:, self.domain]
        require((x.sum(axis=1) == pts.sum(axis=1)).all(), "coordinates")
        gaps = (self.A @ x.astype(np.int32).T - self.rhs[:, None]).T.copy()
        require(np.min(gaps) >= 0, "infeasible source")
        for k, r in enumerate(x):
            g = gaps[k].tolist()
            for i in np.flatnonzero(r):
                mask = self.all ^ (1 << int(i))
                for j, v in self.prune[i]:
                    if v > g[j]:
                        mask &= self.support[j][v - g[j] - 1]
                        if not mask:
                            break
                while mask:
                    j = (mask & -mask).bit_length() - 1
                    h = pts[k].copy()
                    h[self.domain[i]] -= 1
                    h[self.domain[j]] += 1
                    yield k, h
                    mask &= mask - 1


def run(a):
    t = np.loadtxt(a.anchor, dtype=np.int64)
    A = sparse.load_npz(a.root / "premises.npz")
    rhs = np.load(a.root / "rhs.npy")
    b, _ = load(a.prefix)
    ids = read(a.previous / "grade.json")["d3"]
    first = read_layer(a.previous, "d3")[ids, :667]
    rest = panel([a.root / "full.points", a.root / "full.1.points"])[:, :667]
    seeds = np.vstack([first, rest])
    alive, _ = hits(b, lift(b, seeds), t)
    x = seeds[alive]
    seeds = x.copy()
    # Add a sample of bank rows for fast rejection. No finding relies on the sample.
    active = sorted(set(map(int, read(a.root / "full.json")["cover"])))
    require(b.rows[active, 667:].max() <= 0, "row")
    As = b.rows[active, :667]
    comb = sparse.vstack([A, As], format="csr")
    require(np.max(comb.data, initial=0) < 256, "coefficient")
    scan = Adjacent(comb, np.r_[rhs, b.rhs[active]])
    seen = {r.tobytes() for r in x}
    edges = []
    waves = []
    result = []
    print("start", len(x), "domain", scan.W, flush=True)
    total = 0
    while True:
        candidates = []
        parents = []
        for j, h in scan.generate(x):
            if h.tobytes() in seen:
                continue
            seen.add(h.tobytes())
            parents.append(total + j)
            candidates.append(h)
            if len(seen) >= a.limit:
                break
        total += len(x)
        if not candidates:
            break
        y = np.stack(candidates)
        accepted = []
        for i in range(0, len(y), 160):
            valid, _ = hits(b, lift(b, y[i : i + 160]), t)
            accepted.extend(np.flatnonzero(valid) + i)
        x = y[accepted]
        edges.extend(int(parents[j]) for j in accepted)
        waves.append([len(candidates), len(x)])
        print(
            len(waves),
            len(candidates),
            len(x),
            "seen",
            len(seen),
            "accepted",
            len(edges),
            flush=True,
        )
        if not len(x):
            break
        result.extend(x)
        if len(seen) >= a.limit:
            break
    hist = {}
    if result:
        solutions = lift(b, np.stack(result))
        output(a.out, solutions)
        k, c = np.unique(
            np.maximum(solutions[:, :667] - t, 0).sum(axis=1), return_counts=True
        )
        hist = dict(zip(k.tolist(), c.tolist(), strict=True))
    print(hist)
    a.out.with_suffix(".json").write_bytes(
        encode(
            {
                "seeds": len(seeds),
                "total_visited": len(seen),
                "parents": edges,
                "waves": waves,
                "cap": len(seen) >= a.limit,
                "distances": hist,
            }
        )
    )


if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    for k in ("anchor", "root", "previous", "prefix", "out"):
        cli.add_argument(k, type=Path)
    cli.add_argument("--limit", type=int, default=8000)
    run(cli.parse_args())
