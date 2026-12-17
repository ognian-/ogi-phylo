"""Incremental, bounded-width search over the same-partition relabeling envelope.

A message records one complete named subtree for all columns. The sitewise
inside/outside relaxation supplies priorities only. All hypotheses are checked
on the real physical grammar when published.
"""

from collections import defaultdict
from time import process_time_ns

import numpy as np

from cursors_rights import require
from cursors_rights_bridge import arc


def lift(matrix):
    """Minimum conditional price after crossing one biallelic tree edge."""
    return np.minimum(matrix, matrix[..., ::-1] + 1)


def keep(scores, options, width):
    """Retain the first attaining representative of each distinct cost vector."""
    seen = set()
    out = []
    for i in np.argsort(scores, kind="stable"):
        row = options[i]
        signature = row[1].tobytes()
        if signature in seen:
            continue
        seen.add(signature)
        out.append(row)
        if len(out) == width:
            break
    return out


class WitnessChart:
    def __init__(self, msg, weights, width, context=True):
        require(width >= 1 and weights.ndim == 1 and len(weights), "invalid beam")
        self.width = width
        self.context = context
        self.weights = weights
        self.slots = defaultdict(lambda: defaultdict(set))
        self.parents = defaultdict(set)
        self.inside = {k: v[0].astype(np.int32) for k, v in msg.items()}
        self.zero = np.zeros((len(weights), 2), np.int32)
        self.ref = self.zero.copy()
        self.ref[:, 1] = 1 << 25
        self.partial = {}
        self.inside_sum = {}
        self.conditional = {None: self.ref}
        self.outside = {}
        self.active = {k: [(k, v)] for k, v in self.inside.items()}
        self.frontiers = {}

    def rank(self, items, context):
        self.enumerated += len(items)
        self.max_batch = max(self.max_batch, len(items))
        if len(items) <= 1:
            return items
        matrix = np.stack([m for _, m in items])
        score = (matrix + context).min(axis=2) @ self.weights
        return keep(score, items, self.width)

    def beams(self, u):
        # A complete witness on one physical child partition cannot be
        # assembled by selecting a different sibling alternative per column.
        context = self.conditional[u] if self.context or u is None else self.zero
        partial = [((), self.zero)]
        rest = sum(self.partial[u].values())
        for s in sorted(self.slots[u]):
            children = self.slots[u][s]
            rest = rest - self.partial[u][s]
            rows = [p for v in sorted(children, key=repr) for p in self.active[v]]
            # Limit cross products to K by K even on high-degree parent slots.
            if len(rows) > self.width:
                others = self.inside_sum[u] - self.partial[u][s]
                rows = self.rank(rows, context + others)
            expanded = [
                ((*prefix, child), matrix + message)
                for prefix, matrix in partial
                for child, message in rows
            ]
            partial = self.rank(expanded, context + rest)
        return (
            [(shape[0], x) for shape, x in partial]
            if u is None
            else [(shape, lift(x)) for shape, x in partial]
        )

    def advance(self, edges):
        """Apply added physical rights. Labels leave the shape relaxation unchanged."""
        started = process_time_ns()
        self.enumerated = self.max_batch = 0
        changed = set()
        added = 0
        for edge in edges:
            u, s, v = arc(edge)
            if v in self.slots[u][s]:
                continue
            self.slots[u][s].add(v)
            self.parents[v].add((u, s))
            changed.add(u)
            added += 1
        order = sorted(
            (u for u in self.slots if u is not None),
            key=lambda u: (sum(u).bit_count(), u),
        ) + [None]
        # Any changed node can expose a new witness at every ancestor even
        # when its independent site minima stay put.
        for u in order:
            if u not in changed:
                continue
            self.partial[u] = {
                s: np.minimum.reduce([self.inside[v] for v in choices])
                for s, choices in self.slots[u].items()
            }
            self.inside_sum[u] = sum(self.partial[u].values())
            self.inside[u] = (
                self.inside_sum[u] if u is None else lift(self.inside_sum[u])
            )
            changed.update(p for p, _ in self.parents[u])
        affected = set(changed)
        context_changes = 0
        visited = 0
        # Revisit a descendant when its incoming complement could have changed.
        outside_dirty = set(changed)
        for u in reversed(order):
            if u not in outside_dirty:
                continue
            visited += 1
            if u is not None:
                rows = [
                    self.conditional[p] + self.inside_sum[p] - self.partial[p][s]
                    for p, s in self.parents[u]
                ]
                outside = np.minimum.reduce(rows)
                cond = lift(outside)
                self.outside[u] = outside
                if u not in self.conditional or not np.array_equal(
                    cond, self.conditional[u]
                ):
                    context_changes += 1
                    self.conditional[u] = cond
                    affected.add(u)
                elif u not in changed:
                    continue
            for alternatives in self.slots[u].values():
                outside_dirty.update(v for v in alternatives if isinstance(v, tuple))
        recomputed = 0
        for u in order:
            if u not in affected:
                continue
            bank = self.beams(u)
            recomputed += 1
            # A different survivor can change the best extension above u.
            syntax = tuple(t for t, _ in bank)
            if self.frontiers.get(u) != syntax:
                self.frontiers[u] = syntax
                affected.update(p for p, _ in self.parents[u])
            self.active[u] = bank
        margin = int(self.inside[None][:, 0] @ self.weights)
        cost = int(self.active[None][0][1][:, 0] @ self.weights)
        require(margin <= cost, "incoherent lower price")
        stats = {
            "width": self.width,
            "context": int(self.context),
            "price": cost,
            "sitewise": margin,
            "nodes": len(order),
            "new_arcs": added,
            "inside": len(changed),
            "outside": visited,
            "contexts": context_changes,
            "updated": recomputed,
            "expanded": self.enumerated,
            "max_batch": self.max_batch,
            "rows": sum(len(self.active[k]) for k in order),
            "cpu_ns": process_time_ns() - started,
        }
        return self.active[None][0][0], stats
