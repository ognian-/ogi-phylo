"""Simultaneous necessary cut checks for a unique-genotype exact-floor graph.

Cut a realizing tree at the requested edges, after subdividing scored
edges into unit changes. A cut can select any one segment of its original
edge. The resulting connected cells form the tree of laminar split sets.
Each named observation belongs to the smallest containing cell.

After contraction of zero-change edges an intrinsic-floor realization
cannot repeat a genotype. Its precontraction occurrences thus form one
connected subtree. Named occurrences force that subtree through their
cell-to-cell paths. A boundary traversed by one such genotype is a
zero-change edge and cannot also be traversed by another genotype.
Inside each cell, projection of its connected tree component gives a
connected Hamming subgraph. These implications only exclude cases.
"""

from split_proof import bits, conflict


def _cells(universe, reference, required, work):
    """Return oriented cuts, parents and the disjoint named cells."""
    cuts = set()
    for cut in required:
        work.take()
        if type(cut) is not int or cut <= 0 or cut >= universe or cut & ~universe:
            raise ValueError('invalid physical cut')
        cuts.add(universe ^ cut if cut & reference else cut)
    rows = sorted(cuts, key=lambda row: (row.bit_count(), row))
    rows.append(universe)
    parents = []
    cells = rows[:]
    for i, cut in enumerate(rows[:-1]):
        parent = None
        for j in range(i + 1, len(rows)):
            work.take()
            above = rows[j]
            if conflict(cut, above):
                return None
            if parent is None and not cut & ~above:
                parent = j
        parents.append(parent)
        cells[parent] ^= cut
    return rows, parents, cells


def _propagate(forced, unanchored, domains, parents, gates, work):
    """Reachability through admissible cells and zero boundaries."""
    reached = [seed | (unanchored & allowed) for seed, allowed in zip(forced, domains)]
    for child, parent in enumerate(parents):
        work.take()
        reached[parent] |= reached[child] & gates[child] & domains[parent]
    for child in reversed(range(len(parents))):
        work.take()
        reached[child] |= reached[parents[child]] & gates[child] & domains[child]
    return reached


def _reachable_genotypes(edges, domain, seeds, work):
    """Connected component in the allowed Hamming graph."""
    reached = 0
    wave = seeds & -seeds
    while wave:
        reached |= wave
        neighbors = 0
        for i in bits(wave):
            work.take()
            neighbors |= edges[i]
        wave = neighbors & domain & ~reached
    return reached


def possible(network, required, work):
    """Check one exact-floor graph against all simultaneous required cuts.

    True leaves the case open. False excludes this unique-genotype graph.
    A work refusal propagates from the caller's meter.
    """
    shape = _cells(network.universe, network.reference_bit, required, work)
    if shape is None:
        return False
    rows, parents, cells = shape
    if not parents:
        return True
    groups, edges = network.groups, network.edges
    work.take(len(groups))
    if len(set(network.genomes)) != len(groups):
        raise ValueError('simultaneous cut scope requires unique genotypes')
    all_genotypes = (1 << len(groups)) - 1
    forced = [0] * len(cells)
    gates = [all_genotypes] * len(parents)
    inside = [0] * len(parents)
    outside = [0] * len(parents)
    unanchored = 0
    for i, names in enumerate(groups):
        work.take()
        genome = 1 << i
        if not names:
            unanchored |= genome
            continue
        for cell, label in enumerate(cells):
            work.take()
            if names & label:
                forced[cell] |= genome
        for child, parent in enumerate(parents):
            work.take()
            within = names & rows[child]
            beyond = names & ~rows[child]
            if within:
                inside[child] |= genome
            if beyond:
                outside[child] |= genome
            if within and beyond:
                if gates[child] != all_genotypes:
                    return False
                gates[child] = genome
                forced[child] |= genome
                forced[parent] |= genome

    domains = [all_genotypes] * len(cells)
    while True:
        candidates = _propagate(forced, unanchored, domains, parents, gates, work)
        for cell, seeds in enumerate(forced):
            work.take()
            if not candidates[cell]:
                return False
            if seeds:
                connected = _reachable_genotypes(edges, candidates[cell], seeds, work)
                if seeds & ~connected:
                    return False
                candidates[cell] = connected
        if candidates == domains:
            break
        domains = candidates

    remaining = 0
    for domain in domains:
        work.take()
        remaining |= domain
    if remaining != all_genotypes:
        return False

    for child, parent in enumerate(parents):
        work.take()
        left, right = domains[child], domains[parent]
        if left & right:
            # A zero boundary can reuse one genotype on both sides.
            continue
        # A nonzero boundary can use a unit edge. Its endpoint genotypes
        # cannot have any named occurrence across the boundary from it.
        left &= ~outside[child]
        right &= ~inside[child]
        for i in bits(left):
            work.take()
            if edges[i] & right:
                break
        else:
            return False
    return True
