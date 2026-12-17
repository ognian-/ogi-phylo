"""Reconcile native admission with exact small-panel physical and named languages."""

from functools import cache
from pathlib import Path

import numpy as np

from alternatives_rights import SEED as OLD_SEED
from alternatives_rights import ft, native, require
from bundles_probe import compressed
from cursors_rights import SEED
from memory_temporal_physical import rights
from preserve_signal_delta import Delta
from preserve_signal_quotient import language


class Panel:
    """One-founder cache of subtree Sankoff messages, free of stored states."""

    def __init__(self, group, case):
        seed = SEED if group == "fresh" else OLD_SEED
        data = ft.data(f"literal-{seed}/{case}")
        tips, msg, weights = compressed(data)

        @cache
        def structural(path):
            return frozenset(rights(native(Path(path)), tips))

        @cache
        def costs(node):
            if isinstance(node, int):
                return msg[node][0]
            raw = sum(costs(v) for v in node)
            return np.minimum(raw, raw[:, ::-1] + 1)

        @cache
        def price(node):
            # Include the last state transition to the immutable reference.
            return int(costs(node)[:, 0] @ weights)

        @cache
        def names(edges):
            n = Delta(edges, edges).total
            require(0 < n <= 100_000, "diagnostic enumeration cap")
            result = frozenset(language(edges))
            require(0 < len(result) <= n, "bad quotient")
            return result

        self.structural = structural
        self.price = price
        self.names = names

    def minimum(self, edges):
        return min(map(self.price, self.names(edges)))

    def union(self, left, right):
        """Price the new paths enabled only by merging these two full grammars."""
        old = self.names(left)
        other = self.names(right)
        extra = self.names(left | right) - (old | other)
        delta = Delta(left, right)
        lower = min(self.minimum(left), self.minimum(right))
        better = [self.price(t) for t in extra if self.price(t) < lower]
        return {
            "a": len(old),
            "b": len(other),
            "a_only": len(old - other),
            "b_only": len(other - old),
            "union": len(old | other),
            "mixed_physical": delta.mixed,
            "mixed_named": len(extra),
            "better": len(better),
            "standalone": lower,
            "surplus": lower - min([lower, *better]),
        }
