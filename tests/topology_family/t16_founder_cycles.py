"""Campaign XXXII control, using triangle boundaries in common edge coordinates.

For E contained in F, any boundary of F supported on E is a cycle of E.
The persistent rank is therefore dim Z(E) minus dim B(F) plus the rank of
the F boundaries restricted to F minus E. Ranks are over the binary field.
"""

from itertools import combinations
from random import Random


BIT = {k: 1 << i for i, k in enumerate(combinations(range(24), 2))}


def rank(vectors):
    basis = {}
    for value in vectors:
        while value:
            i = value.bit_length()
            if i not in basis:
                basis[i] = value
                break
            value ^= basis[i]
    return len(basis)


def graph(menu, cutoff):
    edges = {tuple(sorted(k)) for k, r in menu.items() if r["quote"] <= cutoff}
    neighbors = [set() for _ in range(24)]
    for a, b in edges:
        neighbors[a].add(b)
        neighbors[b].add(a)
    triangles = [BIT[a, b] | BIT[b, c] | BIT[a, c] for a, b in sorted(edges)
                 for c in sorted(neighbors[a] & neighbors[b]) if c > b]
    return edges, neighbors, triangles, sum(BIT[k] for k in edges)


def dimensions(g, removed):
    edges, _, triangles, _ = g
    n = len(edges) - int(removed in edges)
    boundaries = rank(t for t in triangles if not (t & BIT.get(removed, 0)))
    z = n - rank((1 << a) | (1 << b) for a, b in sorted(edges) if (a, b) != removed)
    return z, boundaries


def decorate(menu):
    levels = sorted({r["quote"] for r in menu.values()})[:3]
    loops = {k: [] for k in menu}
    graph_features = {k: [] for k in menu}
    ranks = []
    for cutoff in levels:
        early = graph(menu, cutoff)
        late = graph(menu, cutoff + 1)
        z, e = dimensions(early, None)
        v, f = dimensions(late, None)
        outside = late[3] ^ early[3]
        image = z - f + rank(t & outside for t in late[2])
        ranks.append((cutoff, z - e, v - f, image))
        stats = {}
        for edge in late[0]:
            bit = BIT[edge]
            a, b = dimensions(early, edge) if edge in early[0] else (z, e)
            c, d = dimensions(late, edge)
            surviving = a - d + rank(t & outside for t in late[2] if not t & bit)
            through = (a - f + rank(t & (outside | bit) for t in late[2])
                       if image and edge in early[0] else image)
            stats[edge] = [z - e - a + b, v - f - c + d, image - surviving, image - through]
        for x, y in menu:
            edge = tuple(sorted((x, y)))
            loops[x, y].extend(stats.get(edge, [0] * 4))
            for edges, neighbors, _, _ in (early, late):
                u, w = neighbors[x], neighbors[y]
                graph_features[x, y].extend([int(edge in edges), len(u), len(w), len(u & w)])
    for k in menu:
        loops[k].extend([0] * (12 - len(loops[k])))
        graph_features[k].extend([0] * (24 - len(graph_features[k])))
    shuffled = list(loops.values())
    Random(320).shuffle(shuffled)
    for k, artificial in zip(menu, shuffled, strict=True):
        a, b = graph_features[k], loops[k]
        menu[k].update(degree=a, cycles=b, both=a + b, shuffle=artificial)
    return ranks
