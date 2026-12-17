"""Price a partition forced by a set of homoplasy-free pinned sites."""

import argparse
from pathlib import Path
from time import monotonic

import numpy as np
from active_parity_project import price
from construct_records import encode, require
from repairs_branch import parse, read, roster
from turns_branch import load


def sets(root, prefix, all_rows=False):
    paid = read(root / "last.tree")
    ids = set()

    def f(t):
        if type(t[0]) is int:
            f(t[2])
            f(t[3])
            return
        for i, v in t:
            ids.add(i)

    f(paid)
    b, d = load(prefix)
    parent = read(prefix.with_suffix(".info"))["prior"]
    labels = read(prefix.with_suffix(".extra"))
    ids.update(d["active"][d["y"] > 1e-10].tolist())
    items = {}
    for i in sorted(ids):
        if i < 117560:
            continue
        if i >= parent:
            supports, units, _r = parse(labels[i - parent])
        else:
            row = b.rows[i]
            if (
                not (row.data == 1).all()
                or row.indices[-1] >= 667
                or len(row.data) > 32
            ):
                continue
            supports, units = [tuple(map(int, row.indices))], [int(b.rhs[i])]
        for s, w in zip(supports, units, strict=True):
            s = tuple(s)
            items[s] = max(items.get(s, 0), w)
    return list(items), np.array(list(items.values())), d


def tight(raw, supports, library):
    values = price(library, raw, supports)
    return values[:, 0] - 1 + values[:, 2]


def scan(a):
    t = monotonic()
    keys, debit, d = sets(a.root, a.prefix)
    x = d["x"][:667]
    raw = np.load(a.raw)["raw"]
    require(raw.shape[0] == 667 and raw.max() <= 3, "sites")
    pts = roster(a.root)
    keep = np.flatnonzero(np.asarray(read(a.prefix.with_suffix(".hits"))) == 0)
    X = pts[keep, :667]
    base = np.array([raw.max(axis=1)[list(s)].sum() for s in keys], dtype=np.int64)
    np.array([len(s) for s in keys])
    delta = np.array([X[:, s].sum(1) for s in keys]) - debit[:, None]
    frac = np.array([x[list(s)].sum() for s in keys]) - debit
    print(
        "supports",
        len(keys),
        "live",
        len(X),
        "X min",
        delta.min(),
        "price min",
        frac.min(),
        flush=True,
    )
    split = {}
    for i, pattern in enumerate(raw):
        labels = {c: np.flatnonzero(pattern == c) for c in set(pattern)}
        if min(map(len, labels.values())) < 2 or np.min(X[:, i]) > 0:
            continue
        split.setdefault(pattern.tobytes(), []).append(i)
    print("possible", len(split), flush=True)
    proposals = []
    hits = np.zeros(len(X), dtype=int)
    gain = 0.0
    by_label = []
    for ranks in sorted(split.values(), key=lambda z: x[z].min()):
        i = ranks[0]
        labels = [np.flatnonzero(raw[i] == c) for c in set(raw[i])]
        cond = sum(tight(raw[:, subset], keys, a.so) for subset in labels)
        same = np.array([i in s for s in keys], dtype=int)
        # Within each p-class the pinned site does not contribute, while
        # subtracting the individual floors must also omit that site's price.
        # If i is outside S, add just the incremental pin charge.
        new = cond - base + same * int(raw[i].max())
        more = new - debit
        ids = np.flatnonzero(more > 0)
        by_label.append([int(i), len(ids)])
        for u in ids:
            for j in ranks:
                if i != j and same[u]:
                    continue
                h = delta[u] + X[:, j] * more[u] < more[u]
                lp = -frac[u] + more[u] * (1 - x[j])
                if h.any() or lp > 1e-7:
                    hits += h
                    gain = max(gain, float(lp))
                    proposals.append(
                        [
                            list(keys[u]),
                            int(debit[u]),
                            int(j),
                            int(more[u]),
                            int(h.sum()),
                            float(lp),
                        ]
                    )
        if len(by_label) % 12 == 0:
            print(
                "pins",
                len(by_label),
                len(proposals),
                int(sum(hits > 0)),
                gain,
                round(monotonic() - t, 1),
                flush=True,
            )
    print(
        "final",
        len(by_label),
        len(proposals),
        int(sum(hits > 0)),
        gain,
        round(monotonic() - t, 1),
        flush=True,
    )
    a.out.with_suffix(".json").write_bytes(encode(proposals))
    a.out.with_suffix(".stats").write_bytes(encode(by_label))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    for key in ("root", "prefix", "raw", "so", "out"):
        cli.add_argument(key, type=Path)
    scan(cli.parse_args())
