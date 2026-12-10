"""Bounded coherent exterior rows for a laminar topology scaffold.

Each profile keeps one common refinement across all original columns. The
exterior of a fixed cut is a refinement rerooted toward that cut, with the
fixed reference included as an observed terminal. Completed rows are sorted
by their aggregate baseline. An unfinished bank returns None and carries no
pruning authority. The scaffold's optional forbidden splits are relaxed here.
"""


class _Cap(Exception):
    pass


class _Region:
    def __init__(self, solver, cover, children):
        self._solver = solver
        self._cover = cover
        self._children = children
        self._full = (1 << len(children)) - 1
        self._inside_cells = {}
        self._outside_cells = {}

    def _inside(self, subset):
        if subset in self._inside_cells:
            return self._inside_cells[subset]
        if subset & (subset - 1) == 0:
            result = self._solver._inside(self._children[subset.bit_length() - 1])
        else:
            self._solver._check_cap()
            rows, dominators = {}, []
            anchor = subset & -subset
            left = (subset - 1) & subset
            while left:
                if left & anchor:
                    self._solver._join(self._inside(left), self._inside(subset ^ left), rows, dominators)
                left = (left - 1) & subset
            result = self._solver._seal(rows)
            self._solver.inside_cells += 1
        self._inside_cells[subset] = result
        return result

    def _outside(self, subset):
        if subset in self._outside_cells:
            return self._outside_cells[subset]
        remaining = self._full ^ subset
        if not remaining:
            result = self._solver._outside(self._cover)
        else:
            self._solver._check_cap()
            rows, dominators = {}, []
            # At the exterior root, the ancestral port is always on the
            # left. The right branch receives a nonempty set of siblings.
            right = remaining
            while right:
                self._solver._join(self._outside(subset | right), self._inside(right), rows, dominators)
                right = (right - 1) & remaining
            result = self._solver._seal(rows)
            self._solver.outside_cells += 1
        self._outside_cells[subset] = result
        return result

    def message(self, subset):
        """Return sorted coherent exterior rows, or None after a budget stop."""
        if subset <= 0 or subset > self._full:
            raise ValueError("coherent exterior requires a nonempty local child subset")
        try:
            result = self._outside(subset)
        except _Cap:
            self._solver.capped_queries += 1
            return None
        self._solver.complete_queries += 1
        if not result:
            self._solver.empty_queries += 1
        return result


class CoherentOutside:
    """Construct selected exterior banks under one cumulative allowance."""

    def __init__(self, terminals, reference, all_sites, children, *, join_cap, row_cap,
                 dominance_limit=16):
        self._columns = all_sites
        self._root = (1 << len(terminals)) - 1
        self._children = {cover: tuple(pieces) for cover, pieces in children.items()}
        self._parents = {}
        self._regions = {}
        self._join_cap = join_cap
        self._row_cap = row_cap
        self._dominance_limit = dominance_limit
        self._stop = None
        self.joins = 0
        self.created_rows = 0
        self.inside_cells = 0
        self.outside_cells = 0
        self.frontier_max = 0
        self.equal_or_dearer = 0
        self.dominance_checks = 0
        self.dominated = 0
        self.complete_queries = 0
        self.empty_queries = 0
        self.capped_queries = 0
        if not self._root or min(all_sites, join_cap, row_cap, dominance_limit) < 0:
            raise ValueError("invalid coherent exterior basis or cap")
        self._reference = self._observed(reference)
        self._terminals = {1 << rank: self._observed(states) for rank, states in enumerate(terminals)}
        for cover, pieces in self._children.items():
            if len(pieces) < 2 or cover & ~self._root:
                raise ValueError("invalid coherent exterior connector")
            covered = 0
            for index, piece in enumerate(pieces):
                if piece <= 0 or piece & covered or piece in self._parents:
                    raise ValueError("coherent exterior scaffold overlaps")
                self._parents[piece] = cover, 1 << index
                covered |= piece
            if covered != cover:
                raise ValueError("coherent exterior children do not cover their parent")
        known = self._children.keys() | self._terminals.keys()
        if self._parents.keys() != known - {self._root} or self._root not in known:
            raise ValueError("coherent exterior scaffold does not cover the named terminals")

    def _observed(self, masks):
        masks = tuple(masks)
        covered = 0
        for sites in masks:
            if sites < 0 or sites & covered:
                raise ValueError("coherent exterior observations must be concrete")
            covered |= sites
        if len(masks) != 4 or covered != self._columns:
            raise ValueError("coherent exterior observations disagree with the original columns")
        return ((0, masks),)

    def _cap(self, reason):
        self._stop = reason
        raise _Cap

    def _check_cap(self):
        if self._stop is not None:
            raise _Cap

    def _is_dominated(self, masks, cost, dominators):
        for cheaper, other in dominators:
            if cheaper > cost:
                break
            self.dominance_checks += 1
            a, c, g, t = masks
            oa, oc, og, ot = other
            extra = (a & ~oa) | (c & ~oc) | (g & ~og) | (t & ~ot)
            if cheaper + extra.bit_count() <= cost:
                return True
        return False

    def _join(self, first, second, result, dominators):
        for cost_a, (a0, a1, a2, a3) in first:
            for cost_b, (b0, b1, b2, b3) in second:
                if self.joins >= self._join_cap:
                    self._cap("join_cap")
                self.joins += 1
                i0, i1, i2, i3 = a0 & b0, a1 & b1, a2 & b2, a3 & b3
                clash = self._columns ^ (i0 | i1 | i2 | i3)
                masks = (i0 | ((a0 | b0) & clash), i1 | ((a1 | b1) & clash),
                         i2 | ((a2 | b2) & clash), i3 | ((a3 | b3) & clash))
                cost = cost_a + cost_b + clash.bit_count()
                previous = result.get(masks)
                if previous is not None and previous <= cost:
                    self.equal_or_dearer += 1
                    continue
                if dominators and self._is_dominated(masks, cost, dominators):
                    self.dominated += 1
                    continue
                if previous is None:
                    if self.created_rows >= self._row_cap:
                        self._cap("row_cap")
                    self.created_rows += 1
                result[masks] = cost
                if self._dominance_limit and (len(dominators) < self._dominance_limit or cost < dominators[-1][0]):
                    dominators.append((cost, masks))
                    dominators.sort()
                    del dominators[self._dominance_limit:]

    def _seal(self, rows):
        self.frontier_max = max(self.frontier_max, len(rows))
        return tuple(sorted((cost, masks) for masks, cost in rows.items()))

    def _inside(self, cover):
        if cover in self._terminals:
            return self._terminals[cover]
        region = self._region(cover)
        return region._inside(region._full)

    def _outside(self, cover):
        if cover == self._root:
            return self._reference
        parent, index = self._parents[cover]
        return self._region(parent)._outside(index)

    def _region(self, cover):
        if cover not in self._regions:
            self._regions[cover] = _Region(self, cover, self._children[cover])
        return self._regions[cover]

    def region(self, cover, child_covers):
        """Use exactly the chart's child order to identify subset bits."""
        if self._children[cover] != tuple(child_covers):
            raise ValueError("coherent exterior child order differs from the chart")
        return self._region(cover)

    def stats(self):
        return dict(stop=self._stop, joins=self.joins, created_rows=self.created_rows,
                    inside_cells=self.inside_cells, outside_cells=self.outside_cells,
                    frontier_max=self.frontier_max, equal_or_dearer=self.equal_or_dearer,
                    dominance_checks=self.dominance_checks, dominated=self.dominated,
                    complete_queries=self.complete_queries, empty_queries=self.empty_queries,
                    capped_queries=self.capped_queries)
