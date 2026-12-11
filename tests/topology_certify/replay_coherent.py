"""Bounded independent spanning check for exact-floor connector receipts."""

from itertools import combinations


def spanning_scope_possible(network, required, forbidden, work):
    """Check required cuts and forbidden positive splits on one unit tree.

    Every retained network configuration must contain all vertices used by
    its intrinsic-floor realization. Its positive edges therefore form a
    spanning tree. A required split may use a positive edge or a zero-cost
    refinement at one vertex. An admitted spanning tree leaves the case
    open because forbidden zero-cost splits are relaxed here.
    """
    count = len(network.groups)
    root = next(rank for rank, names in enumerate(network.groups) if names & network.reference_bit)
    edges = []
    for left, neighbors in enumerate(network.edges):
        for right in range(left + 1, count):
            work.take()
            if neighbors & (1 << right):
                edges.append((left, right))

    for chosen in combinations(edges, count - 1):
        work.take(count)
        adjacent = [[] for _ in network.groups]
        for left, right in chosen:
            adjacent[left].append(right)
            adjacent[right].append(left)

        parent = {root: root}
        order = [root]
        for here in order:
            for other in adjacent[here]:
                if other not in parent:
                    parent[other] = here
                    order.append(other)
        if len(order) != count:
            continue

        cover = list(network.groups)
        for here in reversed(order[1:]):
            cover[parent[here]] |= cover[here]
        positive = {cover[here] for here in order[1:]}
        if not positive.isdisjoint(forbidden):
            continue

        # A zero junction partitions named leaves into incident branch
        # ports and individual leaves attached at the vertex. Only the
        # branch ports need checking because the leaf atoms are singleton.
        ports = [tuple(network.universe ^ cover[here] if parent[here] == other else cover[other]
                       for other in adjacent[here]) for here in order]
        for cut in required:
            work.take()
            if cut in positive:
                continue
            for junction in ports:
                work.take(1 + len(junction))
                if all(port & cut in (0, port) for port in junction):
                    break
            else:
                break
        else:
            return True
    return False
