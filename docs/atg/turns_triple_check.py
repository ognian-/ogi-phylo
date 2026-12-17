"""Audit the incidence argument independently on exhaustive small product networks."""

from collections import Counter

from construct_records import require
from cursors_cover_overlap import exact, words
from cursors_cover_triples import nullity


def check(shape, parts):
    domain = words(shape)
    mult = tuple(sum(i in p for p in parts) for i in range(len(shape)))
    upper = exact(shape, mult)
    once = exact(shape, (1,) * len(shape))
    labels = []
    minima = []
    for p in parts:
        d = tuple(shape[i] for i in p)
        index = {v: i for i, v in enumerate(words(d))}
        labels.append([index[tuple(w[i] for i in p)] for w in domain])
        minima.append(exact(d, (1,) * len(p)))
    stats = Counter()
    for mask in range(1, len(upper)):
        ids = [j for j in range(len(domain)) if (mask >> j) & 1]
        r = nullity(sum(1 << (16 * j + labels[j][i]) for j in range(3)) for i in ids)
        floor = sum(
            v[sum(1 << t for t in {l[i] for i in ids})]
            for v, l in zip(minima, labels, strict=True)
        )
        require(floor + r <= upper[mask], "overstatement")
        stats["checked"] += 1
        stats["premium"] += int(r > 0)
        stats["tight_positive"] += int(r > 0 and floor + r == upper[mask])
        stats["wrong_if_once"] += int(floor + r > once[mask])
    print(shape, parts, stats, flush=True)
    return stats


if __name__ == "__main__":
    total = Counter()
    for shape, parts in [
        ((2, 2, 2), ((0,), (1,), (2,))),
        ((2, 2, 2), ((0, 1), (1, 2), (0, 2))),
        ((2, 2, 2, 2), ((0, 1), (0, 2), (0, 3))),
        ((2, 2, 3), ((0,), (1, 2), (0, 2))),
        ((3, 2, 2), ((0,), (1,), (2,))),
        ((2, 2, 2, 2), ((0, 1), (1, 2), (2, 3))),
    ]:
        total += check(shape, parts)
    print(total)
    require(min(total.values()) > 0, "missing controls")
