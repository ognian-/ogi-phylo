"""Per-column outside lower envelopes for a laminar topology scaffold.

A closed message has an aggregate baseline and four bitplanes. Each site's
conditional cost is its baseline plus one when the conditioned state is absent
from its mask. Baselines can be summed across sites because the differences
only affect the attachment masks. Columns may choose different refinements in
this relaxation. Its outside messages therefore lower-bound every coherent
completion in the scaffold.
"""

_PALETTES = tuple(
    (palette.bit_count() - 1, tuple(state for state in range(4) if palette & (1 << state)))
    for palette in range(1, 15)
)


class _Message:
    __slots__ = ("baseline", "masks", "misses")

    def __init__(self, baseline, masks, columns):
        self.baseline = baseline
        self.masks = masks
        covered = [0] * 15
        for palette in range(1, 15):
            state = palette & -palette
            covered[palette] = covered[palette ^ state] | masks[state.bit_length() - 1]
        self.misses = tuple(columns ^ hits for hits in covered[1:])

    def value(self):
        return self.baseline, self.masks


def _close(messages, columns):
    """Relax a connector joining the conditioned port and incident messages."""
    # At a site, a connector that uses palette P must pay at least |P|-1
    # unit changes. Every incident message pays one if it misses P. The full
    # palette offers cost three at every site and every conditioned state.
    # Thus only prices zero, one and two need to be evaluated explicitly.
    attainable = [[0] * 4 for _ in range(3)]
    for palette, (fixed, states) in enumerate(_PALETTES):
        exact = [columns] + [0] * (2 - fixed)
        for message in messages:
            missed = message.misses[palette]
            if not missed:
                continue
            for count in range(len(exact) - 1, 0, -1):
                exact[count] ^= (exact[count] ^ exact[count - 1]) & missed
            exact[0] &= ~missed
        for count, positions in enumerate(exact):
            for state in states:
                attainable[fixed + count][state] |= positions

    unpriced = columns
    masks = [0] * 4
    added = 0
    for price, row in enumerate(attainable):
        hits = 0
        for state in range(4):
            minimum = row[state] & unpriced
            masks[state] |= minimum
            hits |= minimum
        added += price * hits.bit_count()
        unpriced ^= hits
    for state in range(4):
        masks[state] |= unpriced
    added += 3 * unpriced.bit_count()
    # Adding a conditioned state to a cheapest palette raises its price by
    # at most one. Every state outside the minimum masks therefore pays one.
    return _Message(sum(message.baseline for message in messages) + added, tuple(masks), columns)


class _Region:
    def __init__(self, demand, outside, children):
        self._demand = demand
        self._outside = outside
        self._inside = tuple(demand._inside(child) for child in children)
        self._full = (1 << len(children)) - 1
        self._messages = {self._full: outside}

    def _message(self, subset):
        if subset <= 0 or subset > self._full:
            raise ValueError("outside demand requires a nonempty local child subset")
        if subset not in self._messages:
            incident = [self._outside]
            omitted = self._full ^ subset
            while omitted:
                child = omitted & -omitted
                incident.append(self._inside[child.bit_length() - 1])
                omitted ^= child
            self._demand.outside_folds += 1
            self._demand.palette_inputs += len(incident)
            self._messages[subset] = _close(incident, self._demand.columns)
        return self._messages[subset]

    def message(self, subset):
        """Return the outside baseline and state bitplanes for a child subset."""
        return self._message(subset).value()


class OutsideDemand:
    """Build relaxed inside and outside messages lazily on the chart's scaffold."""

    def __init__(self, terminals, reference, all_sites, children):
        self.columns = all_sites
        self._root = (1 << len(terminals)) - 1
        self._children = {cover: tuple(pieces) for cover, pieces in children.items()}
        self._parents = {}
        self._regions = {}
        self._insides = {}
        self.inside_folds = 0
        self.outside_folds = 0
        self.palette_inputs = 0
        if not self._root or all_sites < 0:
            raise ValueError("invalid outside demand basis")
        self._reference = self._observed(reference)
        for rank, states in enumerate(terminals):
            self._insides[1 << rank] = self._observed(states)
        for cover, pieces in self._children.items():
            if len(pieces) < 2 or cover & ~self._root:
                raise ValueError("invalid outside demand connector")
            covered = 0
            for index, piece in enumerate(pieces):
                if piece <= 0 or piece & covered or piece in self._parents:
                    raise ValueError("outside demand scaffold overlaps")
                self._parents[piece] = cover, 1 << index
                covered |= piece
            if covered != cover:
                raise ValueError("outside demand children do not cover their parent")
        known = self._children.keys() | self._insides.keys()
        if self._parents.keys() != known - {self._root} or self._root not in known:
            raise ValueError("outside demand scaffold does not cover the named terminals")

    def _observed(self, masks):
        masks = tuple(masks)
        covered = 0
        for sites in masks:
            if sites < 0 or sites & covered:
                raise ValueError("outside demand observations must be concrete")
            covered |= sites
        if len(masks) != 4 or covered != self.columns:
            raise ValueError("outside demand observations disagree with the original columns")
        return _Message(0, masks, self.columns)

    def _inside(self, cover):
        if cover not in self._insides:
            messages = [self._inside(child) for child in self._children[cover]]
            self.inside_folds += 1
            self.palette_inputs += len(messages)
            self._insides[cover] = _close(messages, self.columns)
        return self._insides[cover]

    def _outside(self, cover):
        if cover == self._root:
            return self._reference
        parent, index = self._parents[cover]
        return self.region(parent, self._children[parent])._message(index)

    def region(self, cover, child_covers):
        """Use exactly the chart's child order to identify subset bits."""
        children = self._children[cover]
        if children != tuple(child_covers):
            raise ValueError("outside demand child order differs from the chart")
        if cover not in self._regions:
            self._regions[cover] = _Region(self, self._outside(cover), children)
        return self._regions[cover]

    def stats(self):
        return dict(inside_folds=self.inside_folds, outside_folds=self.outside_folds,
                    palette_inputs=self.palette_inputs,
                    cached_outside_messages=sum(len(region._messages) for region in self._regions.values()))
