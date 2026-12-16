"""Exact conditional optima by summing cost diagrams over the same physical slots."""

import numpy as np

from frontier_actions import require

MEMORY = "atg-memory.Vqv2L2c4"


class Weighted:
    """Root (cost, id) with minimum cost 0 below every node. Zero is terminal."""

    def __init__(self, budget=1500000):
        self.budget = budget
        self.rank = [-1]
        self.branches = [()]
        self.keys = {}
        self.sums = {}
        self.constraints = {}

    def node(self, slot, kids):
        first = kids[0]
        if all(x == first for x in kids):
            return first
        floor = min(x for x, c in kids)
        norm = tuple((x - floor, c) for x, c in kids)
        key = (slot, norm)
        if key not in self.keys:
            require(len(self.rank) < self.budget, "sum diagram budget")
            self.keys[key] = len(self.rank)
            self.rank.append(slot)
            self.branches.append(norm)
        return floor, self.keys[key]

    def project(self, data):
        """Remove unused intermediate Fitch diagrams. Hash-cons translated functions."""
        rank, begin, edge, roots = [
            data[k].tolist() for k in ("rank", "begin", "edge", "roots")
        ]
        mapping = {}

        def visit(i):
            if i <= 0:
                return (-i, 0)
            if i not in mapping:
                kids = tuple(visit(j) for j in edge[begin[i] : begin[i + 1]])
                mapping[i] = self.node(rank[i], kids)
            return mapping[i]

        return [visit(i) for i in roots]

    def zip(self, a, b):
        if self.rank[a] < self.rank[b]:
            for db, y in self.branches[b]:
                yield 0, a, db, y
        elif self.rank[a] > self.rank[b]:
            for da, x in self.branches[a]:
                yield da, x, 0, b
        else:
            for (da, x), (db, y) in zip(
                self.branches[a], self.branches[b], strict=True
            ):
                yield da, x, db, y

    def add(self, a, b):
        if not a or not b:
            return 0, a or b
        key = (min(a, b), max(a, b))
        if key not in self.sums:
            kids = []
            for da, x, db, y in self.zip(a, b):
                cost, s = self.add(x, y)
                kids.append((cost + da + db, s))
            self.sums[key] = self.node(max(self.rank[a], self.rank[b]), kids)
        return self.sums[key]

    def total(self, roots):
        """Balanced sum. Cluster by the first slot to limit intermediate width."""
        level = sorted(roots, key=lambda x: self.rank[x[1]])
        while len(level) > 1:
            nextlevel = []
            for i in range(0, len(level) - 1, 2):
                (x, a), (y, b) = level[i : i + 2]
                z, v = self.add(a, b)
                nextlevel.append((x + y + z, v))
            if len(level) % 2:
                nextlevel.append(level[-1])
            level = nextlevel
        [root] = level
        return root

    def gap(self, a, b):
        """Extra cost in a if b must attain its own minimum."""
        if not a or not b or a == b:
            return 0
        key = (a, b)
        if key not in self.constraints:
            best = float("inf")
            for da, x, db, y in self.zip(a, b):
                if not db and da < best:
                    best = min(best, da + self.gap(x, y))
                    if not best:
                        break
            self.constraints[key] = best
        return self.constraints[key]

    def trace(self, a, b):
        """One optimal physical slot assignment for minimizing a with b fixed at minimum."""
        choices = np.zeros(len(self.order), dtype=np.int32)
        while a or b:
            slot = max(self.rank[a], self.rank[b])
            step = self.gap(a, b)
            for i, (da, x, db, y) in enumerate(self.zip(a, b)):
                if not db and da + self.gap(x, y) == step:
                    choices[self.order[slot]] = i
                    a, b = x, y
                    break
            else:
                raise ValueError("unattained conditional bound")
        return choices

    def query(self, row):
        cost, b = self.total([self.terms[j] for j in row])
        q = self.gap(self.root, b)
        r = self.gap(b, self.root)
        require((q == 0) == (r == 0), "inconsistent optimal supports")
        return cost, q, r

    def batch(self, rows):
        # Derived block nodes can be discarded between batches. Full-score
        # nodes, site responses and the stored slot order remain unchanged.
        mark = len(self.rank)
        result = np.empty((len(rows), 3), dtype=np.int32)
        for i, row in enumerate(rows):
            result[i] = self.query(row)
            if len(self.constraints) > 250_000:
                self.constraints.clear()
            if len(self.rank) - mark > 120_000 or i == len(rows) - 1:
                del self.rank[mark:]
                del self.branches[mark:]
                self.keys = {k: i for k, i in self.keys.items() if i < mark}
                self.sums.clear()
                self.constraints.clear()
        return result


def dfs_slots(oracle):
    """DFS orders slots together with their descendants to avoid interleaving branches."""
    order = []
    seen = set()

    def visit(v):
        if v in seen:
            return
        seen.add(v)
        for j in range(oracle.node[v], oracle.node[v + 1]):
            for child in oracle.child[oracle.slot[j] : oracle.slot[j + 1]]:
                visit(int(child))
            order.append(j)

    visit(oracle.n - 1)
    require(len(order) == len(oracle.slot) - 1, "unreachable slot")
    return order


def compile_slots(oracle, order):
    from memory_shared_diagram import Diagram

    n = len(order)
    inv = {j: i for i, j in enumerate(order)}

    class Ordered(Diagram):
        def choice(self, slot, kids):
            # Raw decisions carry a slot number. Fitch recursion carries a rank.
            return super().choice(n + inv[slot] if slot < n else slot, kids)

    d = Ordered(oracle)
    data = d.export(d.compile())
    data["rank"][1:] -= n
    return data


def solve(oracle, offset):
    model = Weighted(400000)
    order = dfs_slots(oracle)
    data = compile_slots(oracle, order)
    terms = model.project(data)
    a, b = model.total(terms)
    model.order = order
    model.terms = terms
    model.full = offset + a
    model.root = b
    return model
