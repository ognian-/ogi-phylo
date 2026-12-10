"""Bound the cost of repeated projected genomes across required splits."""

from functools import lru_cache

from split_proof import Cover, bits


class RepeatedGenomeFloors:
    def __init__(self, blocks, cover_cap=20_000):
        if cover_cap < 0:
            raise ValueError('negative repeat cover allowance')
        self.genomes = tuple(tuple(block.projected.values()) for block in blocks)
        self.cover_cap = cover_cap
        self.straddlers = lru_cache(maxsize=100_000)(self._straddlers)
        self.debit = lru_cache(maxsize=24_000)(self._debit)

    def _straddlers(self, index, split):
        return sum(1 << genome for genome, tips in enumerate(self.genomes[index])
                   if tips & split and tips & ~split)

    def _debit(self, index, required, cells):
        # If both genotypes straddle a required edge, at least one must
        # occur in two distinct positive-tree vertices. One zero cut can
        # share a single genotype. The union of these pair clauses charges
        # each repeated genotype at most once.
        edges = None
        pending = active_cuts = 0
        for cut in required:
            members = self.straddlers(index, cut)
            active_cuts += bool(members)
            if not (members & (members - 1)):
                continue
            if edges is None:
                edges = [0] * len(self.genomes[index])
            pending |= members
            for genome in bits(members):
                edges[genome] |= members ^ (1 << genome)
        if not active_cuts:
            return 0
        cover = Cover(edges, self.cover_cap).lower(pending)[0] if pending else 0
        # Cutting the scaffold gives one occurrence for every cell in
        # which a genome is observed. A zero cut can join occurrences of
        # only one genome. Any cut used to join two named occurrences
        # must have that genome on both sides.
        extra_cells = sum(sum(bool(tips & cell) for cell in cells) - 1 for tips in self.genomes[index])
        return max(cover, extra_cells - active_cuts)

    def __call__(self, block, required, _forbidden, cells):
        # Identifying repeated genome vertices in the unit-edge tree and
        # taking a spanning tree saves at least one edge per duplication.
        # The result still joins the named observations at the fixed UA.
        return block.lower + self.debit(block.index, required, cells) if required else block.lower
