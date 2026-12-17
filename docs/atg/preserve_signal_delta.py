"""Structural forward counts and goal-directed reconstruction of mixed messages."""

from collections import defaultdict

import numpy as np
from frontier_actions import require


class Delta:
    """Track rights absent from the archive and absent from the candidate separately."""

    def __init__(self, archive, candidate):
        self.slots = defaultdict(lambda: defaultdict(list))
        for edge in archive | candidate:
            u, k, v = edge
            bit = int(edge not in archive) | (2 * int(edge not in candidate))
            self.slots[u][k].append((v, bit))
        self.groups = {}
        self.count = {}
        self.priced = {}
        self.up(None)

    def up(self, u):
        if u in self.count:
            return self.count[u]
        result = {0: 1}
        if not isinstance(u, int):
            require(
                u in self.slots and (u is None or set(self.slots[u]) == set(u[1])),
                "partial production",
            )
            groups = []
            for options in self.slots[u].values():
                support = defaultdict(int)
                variants = defaultdict(list)
                for v, edge in options:
                    for mask, n in self.up(v).items():
                        support[edge | mask] += n
                        variants[edge | mask].append((v, mask))
                merged = defaultdict(int)
                for a, m in result.items():
                    for b, n in support.items():
                        merged[a | b] += m * n
                groups.append(variants)
                result = dict(merged)
            self.groups[u] = groups
        self.count[u] = result
        return result

    @property
    def total(self):
        return sum(self.count[None].values())

    @property
    def mixed(self):
        return self.count[None].get(3, 0)

    def patterns(self, u, goal):
        """Feasible child masks only. Prefix and suffix together must reach the goal."""
        groups = self.groups[u]
        suffix = [{0}]
        for group in reversed(groups):
            suffix.append({x | y for x in group for y in suffix[-1]})

        def gen(keys, current):
            if len(keys) == len(groups):
                require(current == goal, "mask drift")
                yield keys
                return
            rest = suffix[len(groups) - len(keys) - 1]
            for mask in groups[len(keys)]:
                nxt = current | mask
                if any(nxt | s == goal for s in rest):
                    yield from gen((*keys, mask), nxt)

        yield from gen((), 0)

    def project(self, u, goal, tips):
        """Each vector corresponds to one complete physical subtree across all sites."""
        if isinstance(u, int):
            require(goal == 0, "leaf state")
            return tips[u]
        key = (u, goal)
        if key in self.priced:
            return self.priced[key]
        options = []
        groups = self.groups[u]
        for masks in self.patterns(u, goal):
            result = None
            for group, mask in zip(groups, masks, strict=True):
                values = np.concatenate(
                    [self.project(v, m, tips) for v, m in group[mask]]
                )
                if result is None:
                    result = values
                else:
                    n = values.shape[1]
                    result = (result[:, None] + values[None, :]).reshape(-1, n, 2)
            options.append(result)
        out = np.concatenate(options)
        require(len(out) == self.count[u][goal], "path accounting")
        if u is not None:
            out = np.minimum(out, out[:, :, ::-1] + 1)
        self.priced[key] = out
        return out

    def prices(self, tips, weights):
        if self.mixed == 0:
            return np.empty(0, np.int64)
        require(self.mixed <= 65536, "small-panel limit")
        cost = self.project(None, 3, tips)[:, :, 0] @ weights
        require(
            len(cost) == self.mixed
            and all(key[0] is not None or key[1] == 3 for key in self.priced),
            "repriced input",
        )
        return cost
