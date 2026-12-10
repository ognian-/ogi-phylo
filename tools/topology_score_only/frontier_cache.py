"""Reuse a sealed score frontier when its entire pruning context matches."""

from collections import OrderedDict
from functools import cache


class FrontierCache:
    def __init__(self, row_cap):
        if row_cap < 0:
            raise ValueError('negative frontier cache limit')
        self.row_cap = row_cap
        self._basis = None
        self._rows = 0
        self._entries = OrderedDict()

    def bind(self, children, forbidden, cutoff, mode, terminals, reference, all_sites):
        basis = (tuple(tuple(profile) for profile in terminals), tuple(reference), all_sites)
        if basis != self._basis:
            self._entries.clear()
            self._rows = 0
            self._basis = basis
        return _Session(self, children, forbidden, cutoff, mode)


class _Session:
    def __init__(self, owner, children, forbidden, cutoff, mode):
        self.owner = owner
        self.forbidden = tuple(sorted(forbidden))
        self.cutoff = cutoff
        self.mode = mode
        self.hits = self.misses = self.saved_rows = self.evictions = 0

        @cache
        def structure(cover):
            parts = children.get(cover)
            if parts is None:
                return (cover,)
            return cover, tuple(structure(part) for part in parts)

        self.structure = structure

    def key(self, cover, outside_full):
        # Equal closed exterior messages at this port imply equal lower
        # messages at all descendant cells of the same inside scaffold.
        local_forbidden = tuple(split for split in self.forbidden if split & cover == split)
        return self.structure(cover), local_forbidden, self.cutoff, self.mode, outside_full

    def get(self, key):
        entry = self.owner._entries.get(key)
        if entry is None:
            self.misses += 1
            return None
        self.owner._entries.move_to_end(key)
        self.hits += 1
        self.saved_rows += len(entry[0])
        return entry[0]

    def put(self, key, frontier):
        # Every cached frontier is complete and sealed by its chart call.
        # Count even an empty frontier against the bound on retained rows.
        owner = self.owner
        width = max(1, len(frontier))
        if width > owner.row_cap:
            return
        obsolete = owner._entries.pop(key, None)
        if obsolete is not None:
            owner._rows -= obsolete[1]
        while owner._rows + width > owner.row_cap:
            _, (_, removed) = owner._entries.popitem(last=False)
            owner._rows -= removed
            self.evictions += 1
        owner._entries[key] = (frontier, width)
        owner._rows += width

    def stats(self):
        return dict(hits=self.hits, misses=self.misses, reused_rows=self.saved_rows, evictions=self.evictions,
                    retained_rows=self.owner._rows, row_cap=self.owner.row_cap)
