"""Small exact product audit of disjoint-core bounds, including overlap and hidden words."""

from collections import Counter

from construct_records import require
from cursors_cover_overlap import exact, words
from response_proof import center_bonus


def partitions(shape, columns):
    ambient = words(shape)
    dims = tuple(shape[i] for i in columns)
    lookup = {w: i for i, w in enumerate(words(dims))}
    labels = [lookup[tuple(w[i] for i in columns)] for w in ambient]
    return labels, exact(dims, (1,) * len(dims))


def audit(shape, parts):
    mult = tuple(sum(i in p for p in parts) for i in range(len(shape)))
    upper = exact(shape, mult)
    lower = exact(shape, (1,) * len(shape))
    groups = [partitions(shape, p) for p in parts]
    result = Counter()
    for mask in range(1, len(upper)):
        subset = [i for i in range(len(groups[0][0])) if mask & (1 << i)]
        labels = [[l[i] for i in subset] for l, _ in groups]
        r = center_bonus(*labels)
        require(r == center_bonus(labels[0], labels[2], labels[1]), "order dependence")
        base = sum(
            t[sum(1 << i for i in set(obs))]
            for obs, (_, t) in zip(labels, groups, strict=True)
        )
        require(base + r <= upper[mask], "overclaim")
        result["checked"] += 1
        result["positive"] += int(r > 0)
        result["tight"] += int(r > 0 and base + r == upper[mask])
        result["false_charge"] += int(r > 0 and base + r > lower[mask])
    print(shape, parts, result, flush=True)
    return result


if __name__ == "__main__":
    total = Counter()
    for shape, parts in [
        ((4, 2, 2), ((0,), (1,), (2,))),
        ((2, 2, 2, 2), ((0, 1), (2,), (3,))),
        ((2, 2, 2, 2), ((0, 1), (0, 2), (0, 3))),
        ((2, 2, 2, 2), ((0, 1), (1, 2), (0, 3))),
    ]:
        total += audit(shape, parts)
    print(total)
    require(min(total.values()) > 0, "control")
