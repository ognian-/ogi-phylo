"""Combine independent BANK1 extensions before another native refit.

Keep the first bank in full. Further inputs must use the same ordinal
prefix, including all incidence definitions. Handle kind 4 and 5 extensions
by identity, and remap every new modular dependency to the unified order.
"""

import argparse
from pathlib import Path


def require(test, text):
    if not test:
        raise ValueError(text)


def parse(path):
    header, *body = path.read_bytes().splitlines()
    tag, *values = header.split()
    s, c, b, n, k = map(int, values)
    require(tag == b"BANK1" and len(body) == 2 * (n + k), "schema")
    rows = list(zip(body[: n + k], body[n + k :], strict=True))
    return (s, c, b), rows[:n], rows[n:]


def remap(recipe, order):
    op, d, count, *rest = recipe.split()
    require(op == b"K" and len(rest) == int(count) * 2, "recipe")
    parts = sorted(
        (order[int(i)], int(w)) for i, w in zip(rest[::2], rest[1::2], strict=True)
    )
    require(len({i for i, _ in parts}) == len(parts), "alias")
    return b" ".join((op, d, count, *(f"{i} {w}".encode() for i, w in parts)))


def merge(paths):
    base, primitives, cuts = parse(paths[0])
    seen = {entry: i for i, entry in enumerate(primitives)}
    present = {row for row, _ in cuts}
    prefix = next(
        (i for i, (_, p) in enumerate(primitives) if p.startswith((b"P 4 ", b"P 5 "))),
        len(primitives),
    )
    for path in paths[1:]:
        head, new, extra = parse(path)
        require(head == base and new[:prefix] == primitives[:prefix], "base mismatch")
        index = dict(enumerate(range(prefix)))
        for i, entry in enumerate(new[prefix:], start=prefix):
            require(entry[1].startswith((b"P 4 ", b"P 5 ")), "nonprojection extension")
            if entry not in seen:
                seen[entry] = len(primitives)
                primitives.append(entry)
            index[i] = seen[entry]
        for row, recipe in extra:
            if row in present:
                continue
            cuts.append((row, remap(recipe, index)))
            present.add(row)
    header = "BANK1 " + " ".join(map(str, (*base, len(primitives), len(cuts))))
    aa, bb = zip(*(primitives + cuts), strict=True)
    return b"\n".join((header.encode(), *aa, *bb, b""))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("out", type=Path)
    cli.add_argument("banks", type=Path, nargs="+")
    args = cli.parse_args()
    args.out.write_bytes(merge(args.banks))
