#!/usr/bin/env python3
"""Compare the small-component screen against a brute all-allele oracle."""

from itertools import combinations

from cutoff_complement_components import Work, one_connector_floor


def connected(rows, width):
    seen = {min(rows)}
    changed = True
    while changed:
        changed = False
        for x in rows - seen:
            if any(sum((x >> (2*i) & 3) != (y >> (2*i) & 3) for i in range(width)) == 1 for y in seen):
                seen.add(x)
                changed = True
    return seen == rows


def main():
    checked = 0
    work = Work(5_000_000)
    for width, max_size in [(1, 4), (2, 5), (3, 3)]:
        space = set(range(1 << (2*width)))
        universe = space if width < 3 else {0, 1, 3, 4, 5, 12, 16, 19, 23, 28, 47, 63}
        for count in range(1, max_size+1):
            for rows in combinations(sorted(universe), count):
                observed = set(rows)
                if connected(observed, width):
                    expected = count - 1
                elif any(connected(observed | {vertex}, width) for vertex in (space - observed)):
                    expected = count
                else:
                    expected = count + 1
                actual, _, _ = one_connector_floor(rows, width, work)
                assert actual == expected, (width, rows, expected, actual)
                checked += 1
    print(f'Verified {checked} projected sets against an independent all-allele connector oracle.')


if __name__ == '__main__':
    main()
