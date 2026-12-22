"""Offline diagnostic on allowed ancestral genomes. Never adds a named clade."""
from argparse import ArgumentParser
from pathlib import Path

from a19_chai import check, read, result, table


def terminal_deletions(allowed, terminals, w, limit):
    def neighbors(x):
        for j in range(w):
            y = x ^ (1 << j)
            if y in allowed:
                yield y

    def reachable(blocked, keep):
        active = [min(terminals)]
        seen = set(active)
        for x in active:
            for y in neighbors(x):
                if y not in seen and y != blocked and y in keep:
                    seen.add(y)
                    active.append(y)
        return seen

    root = min(terminals)
    required = set(terminals)
    preorder = {root: 0}
    low = preorder.copy()
    below = {root: 1}
    parent = {}
    stack = [(root, neighbors(root))]
    while stack:
        x, candidates = stack[-1]
        y = next(candidates, None)
        if y is None:
            stack.pop()
            if x != root:
                p = parent[x]
                low[p] = min(low[p], low[x])
                below[p] += below[x]
                if low[x] >= preorder[p] and 0 < below[x] < len(terminals):
                    required.add(p)
        elif y not in preorder:
            preorder[y] = low[y] = len(preorder)
            below[y] = int(y in terminals)
            parent[y] = x
            stack.append((y, neighbors(y)))
        elif parent.get(x) != y:
            low[x] = min(low[x], preorder[y])
    check(below[root] == len(terminals), "projected terminals disconnected")
    checked = sorted(required - terminals)[:limit]
    for v in checked:
        check(not terminals <= reachable(v, allowed), "false separating vertex")
    degrees = {x: sum(y in required for y in neighbors(x)) for x in required}
    binary = (len(required) == 2*len(terminals)-2 and len(reachable(None, required)) == len(required)
              and all(d == (1 if v in terminals else 3) for v, d in degrees.items()))
    return len(required), len(checked), int(binary)


def stream(rows, width, left, limit=16384):
    whole = (1 << width)-1
    floor = 2*len(rows)-3
    for m in left:
        check(0 < m < whole and len({x & m for x in rows})+len({x & (m ^ whole) for x in rows})-2 == floor,
              "unequal prefix premise")
    blocks = set(left) | {m ^ whole for m in left}
    allowed = {0}
    probes = 0
    peak = 1
    for j in range(width):
        prefix = (1 << (j+1))-1
        bit = 1 << j
        tests = sorted({m & prefix for m in blocks if m & bit})
        rules = [(m, {x & m for x in rows}) for m in tests]
        following = set()
        for x in sorted(allowed):
            for value in (x, x | bit):
                probes += 1
                if all(value & m in choices for m, choices in rules):
                    following.add(value)
                    if len(following) > limit:
                        yield width, j, "cap", limit+1, probes, "-", "-", "-", "-"
                        return
        allowed = following
        peak = max(peak, len(allowed))
        if j+1 in (min(12, width), width):
            terminals = {x & prefix for x in rows}
            required, checks, binary = terminal_deletions(allowed, terminals, j+1, 16)
            yield width, j+1, "full" if j+1 == width else "prefix", peak, probes, len(allowed), required, checks, binary


def run(scope, panel, out):
    results = []
    for p in range(2, 12):
        sample = f"p{p}"
        source = scope/"chai"/sample
        values = (source/"clean.fasta").read_text().splitlines()[1::2]
        check(values[0] == (source/"ua.txt").read_text().strip() and all(set(x) <= set("AC") for x in values),
              "expected binary Chai controls")
        rows = [int(x[::-1].replace("A", "0").replace("C", "1"), 2) for x in values]
        check(len(set(rows)) == len(rows), "nonunique terminals")
        observed = panel/"search-3771"/sample
        check(result(observed)["minimum_changes"] == 2*len(rows)-3, "missing equal-price witness")
        for arm, path in [("templates", source/"partitions.tsv"), ("search", observed/"partitions.tsv"),
                          ("core", observed/"partition-core.tsv")]:
            left = [int(x["left_hex"], 16) for x in read(path)]
            for row in stream(rows, len(values[0]), left):
                results.append((arm, sample, len(left), *row))
                print(*results[-1], flush=True)
    table(out/"chai-prefix.tsv", "arm sample partitions width reached status peak_prefix probes allowed mandatory "
          "deletions binary", results)


if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    cli.add_argument("scope", type=Path)
    cli.add_argument("panel", type=Path)
    cli.add_argument("out", type=Path)
    args = cli.parse_args()
    run(args.scope, args.panel, args.out)
