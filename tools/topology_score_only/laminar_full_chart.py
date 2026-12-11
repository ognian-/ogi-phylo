"""Score original columns over a bounded binary topology language.

A language supplies an acyclic root, named leaf covers and binary productions.
Its complete cover may relax some topology constraints. The chart keeps all
columns in each response and combines only children from a common production.
It stores numerical frontiers without topology counts or backpointers.
"""

from dataclasses import dataclass, field
from itertools import product

from forced_block_bounds import ReplayLimit
from outside import OutsideDemand
from pruning import PrejoinPruner
from refinement_chart import hierarchy
from split_proof import bits, conflict


@dataclass(frozen=True)
class ScoreBasis:
    full: int
    all_sites: int
    terminals: tuple
    reference: tuple


def score_basis_from_columns(columns, reference_bit, work):
    """Pack original observation partitions, with the fixed reference last.

    Column-local allele renaming preserves unit-cost parsimony. Each supplied
    column receives its own bit even when two partitions coincide.
    """
    if type(reference_bit) is not int or reference_bit < 2 or reference_bit & (reference_bit - 1):
        raise ValueError('invalid fixed-reference rank')
    count = reference_bit.bit_length()
    work.take(1 + count + len(columns) * (count + len(columns).bit_length()))
    packed = [[0] * 4 for _ in range(count)]
    universe = (reference_bit << 1) - 1
    for offset, coordinate in enumerate(sorted(columns)):
        groups = columns[coordinate]
        if type(coordinate) is not int or coordinate <= 0 or not 1 <= len(groups) <= 4:
            raise ValueError('invalid original coordinate or observation partition')
        covered = 0
        for state, group in enumerate(sorted(groups)):
            if type(group) is not int or group <= 0 or group & (covered | ~universe):
                raise ValueError('overlapping or foreign observation group')
            covered |= group
            for index in bits(group):
                packed[index][state] |= 1 << offset
        if covered != universe:
            raise ValueError('column does not cover every observation and the reference')
    return ScoreBasis(reference_bit - 1, (1 << len(columns)) - 1,
                      tuple(map(tuple, packed[:-1])), tuple(packed[-1]))


def _proper_cuts(cuts, named, work):
    work.take(1 + len(cuts))
    if any(type(cut) is not int or cut <= 0 or cut & ~named or cut == named or cut.bit_count() < 2
           for cut in cuts):
        raise ValueError('cut is not a proper named clade')
    return frozenset(cuts)


class _Scaffold:
    complete = True

    def __init__(self, named, required, forbidden, work, exact):
        self.named = named
        self.exact = exact
        self.root = named
        self.forbidden = forbidden
        self.children = {}
        self.parents = {}
        required = sorted(required)
        if forbidden.intersection(required):
            self.root = None
            return
        for index, first in enumerate(required):
            work.take(index + 1)
            if any(conflict(first, required[j]) for j in range(index)):
                self.root = None
                return
        if named & (named - 1):
            work.take(named.bit_count() + (len(required) + 1) ** 2 * (1 + len(required).bit_length()))
            self.children = hierarchy(set(required), named)
            for region, pieces in self.children.items():
                self.parents.update((piece, region) for piece in pieces)

    def cover(self, state):
        return state

    def local(self, cover, work):
        if cover in self.children:
            return cover, (1 << len(self.children[cover])) - 1
        owner = self.parents[cover & -cover]
        while cover & ~owner:
            work.take()
            owner = self.parents[owner]
        pieces = self.children[owner]
        work.take(len(pieces))
        return owner, sum(1 << index for index, piece in enumerate(pieces) if piece & cover)

    def branches(self, cover, work):
        if cover in self.forbidden or not cover & (cover - 1):
            return
        owner, subset = self.local(cover, work)
        pieces = self.children[owner]
        for left in _port_splits(pieces, subset, cover, work):
            right = cover ^ left
            if left not in self.forbidden and right not in self.forbidden:
                yield left, right

    def branches_for(self, cover, left, work):
        if cover in self.forbidden or left in self.forbidden or (cover ^ left) in self.forbidden:
            return
        if left <= 0 or left == cover or left & ~cover:
            return
        owner, subset = self.local(cover, work)
        work.take(subset.bit_count())
        for index in bits(subset):
            part = self.children[owner][index]
            if part & left not in (0, part):
                return
        yield left, cover ^ left

    def branch_partitions(self, cover, work):
        if cover not in self.forbidden and cover & (cover - 1):
            owner, subset = self.local(cover, work)
            work.take(subset.bit_count())
            yield tuple(self.children[owner][index] for index in bits(subset))


def _port_splits(pieces, subset, cover, work):
    anchor = subset & -subset
    siblings = subset ^ anchor
    previous = subset
    left = cover
    part = (siblings - 1) & siblings
    while True:
        current = part | anchor
        changed = previous ^ current
        work.take(1 + changed.bit_count())
        for index in bits(changed):
            left ^= pieces[index]
        yield left
        if not part:
            return
        previous = current
        part = (part - 1) & siblings


def scaffold_language(named, required, forbidden, work, *, exact=True):
    """Represent all binary refinements of a required clade hierarchy lazily."""
    if type(named) is not int or named <= 0 or type(exact) is not bool:
        raise ValueError('invalid scaffold basis or exactness')
    return _Scaffold(named, _proper_cuts(required, named, work), _proper_cuts(forbidden, named, work), work, exact)


def _language_flags(named, languages):
    if not languages or type(named) is not int or named <= 0:
        raise ValueError('missing named topology language')
    for language in languages:
        if (getattr(language, 'named', named) != named or
                (language.root is not None and language.cover(language.root) != named)):
            raise ValueError('language root uses a foreign named cover')
    return all(language.complete for language in languages), all(getattr(language, 'exact', False)
                                                                 for language in languages)


class _Union:
    def __init__(self, named, languages):
        self.named = named
        self.languages = languages
        self.complete, self.exact = _language_flags(named, languages)
        self.root = (-1, None) if any(language.root is not None for language in languages) else None

    def cover(self, state):
        index, child = state
        return self.named if index == -1 else self.languages[index].cover(child)

    def _members(self, state, work):
        index, child = state
        if index != -1:
            yield index, self.languages[index], child
            return
        for index, language in enumerate(self.languages):
            work.take()
            if language.root is not None:
                yield index, language, language.root

    def branches(self, state, work):
        for index, language, child in self._members(state, work):
            for left, right in language.branches(child, work):
                yield (index, left), (index, right)

    def branches_for(self, state, cover, work):
        for index, language, child in self._members(state, work):
            for left, right in _lookup(language, child, cover, self.cover(state), work):
                yield (index, left), (index, right)

    def branch_partitions(self, state, work):
        for _, language, child in self._members(state, work):
            yield from _partitions(language, child, work)


def union_language(named, languages):
    """Union parent alternatives without mixing children of different cases."""
    return _Union(named, tuple(languages))


def _partition(language, left, right, parent):
    covers = language.cover(left), language.cover(right)
    if covers[0] <= 0 or covers[1] <= 0 or covers[0] & covers[1] or covers[0] | covers[1] != parent:
        raise ValueError('product member has a malformed binary production')
    if (covers[0] & -covers[0]) > (covers[1] & -covers[1]):
        return covers[1], right, left
    return covers[0], left, right


def _lookup(language, state, requested, parent, work):
    if hasattr(language, 'branches_for'):
        for left, right in language.branches_for(state, requested, work):
            work.take()
            _partition(language, left, right, parent)
            if language.cover(left) != requested:
                raise ValueError('product member does not match the requested partition')
            yield left, right
    else:
        for left, right in language.branches(state, work):
            work.take()
            cover, left, right = _partition(language, left, right, parent)
            if cover == requested:
                yield left, right
            elif parent ^ cover == requested:
                yield right, left


def _partitions(language, state, work):
    parent = language.cover(state)
    if hasattr(language, 'branch_partitions'):
        for ports in language.branch_partitions(state, work):
            used = 0
            work.take(1 + len(ports) * (1 + len(ports).bit_length()))
            for port in ports:
                if port <= 0 or port & (used | ~parent):
                    raise ValueError('product member has a malformed port partition')
                used |= port
            if len(ports) < 2 or used != parent:
                raise ValueError('product ports must partition the named cover')
            yield tuple(sorted(ports))
    else:
        for left, right in language.branches(state, work):
            work.take()
            cover, _, _ = _partition(language, left, right, parent)
            yield tuple(sorted((cover, parent ^ cover)))


def _coarsen(first, second, leaves, work):
    """Connected components of overlap between two named port partitions."""
    work.take(1 + len(first) + len(second))
    if first == second or len(second) == leaves:
        return first
    if len(first) == leaves:
        return second
    work.take(2 * leaves)
    owner = {tip: index for index, port in enumerate(first) for tip in bits(port)}
    parents = list(range(len(first)))

    def root(index):
        while parents[index] != index:
            work.take()
            parents[index] = parents[parents[index]]
            index = parents[index]
        return index

    for port in second:
        tips = iter(bits(port))
        anchor = owner[next(tips)]
        for tip in tips:
            parents[root(owner[tip])] = root(anchor)
    combined = {}
    for index, port in enumerate(first):
        found = root(index)
        combined[found] = combined.get(found, 0) | port
    return tuple(sorted(combined.values()))


class _Intersection:
    def __init__(self, named, languages, index_cap):
        self.named = named
        self.languages = languages
        self.index_cap = index_cap
        self.complete, self.exact = _language_flags(named, languages)
        roots = tuple(language.root for language in languages)
        self.root = None if None in roots else roots
        if any(language.complete and language.root is None for language in languages):
            self.complete = self.exact = True

    def cover(self, state):
        return self.languages[0].cover(state[0])

    def branch_partitions(self, state, work):
        # A common split may not separate overlapping ports from different
        # layers. Each coarsened partition is one possible menu of indivisible
        # pieces. Exact lookup below keeps all correlated child alternatives.
        parent = self.cover(state)
        leaves = parent.bit_count()
        first = self.languages[0]
        frontier = dict.fromkeys(self._bounded(_partitions(first, state[0], work), work))
        for language, child in zip(self.languages[1:], state[1:], strict=True):
            if not frontier:
                return
            partitions = self._bounded(_partitions(language, child, work), work)
            joined = {}
            for ports in partitions:
                for existing in frontier:
                    row = _coarsen(existing, ports, leaves, work)
                    if len(row) < 2 or row in joined:
                        continue
                    if len(joined) == self.index_cap:
                        raise _Cap('index_cap')
                    joined[row] = None
            frontier = joined
        yield from frontier

    def _bounded(self, rows, work):
        for index, row in enumerate(rows):
            work.take()
            if index == self.index_cap:
                raise _Cap('index_cap')
            yield row

    def branches_for(self, state, cover, work):
        parent = self.cover(state)
        menus = []
        for language, child in zip(self.languages, state, strict=True):
            choices = tuple(self._bounded(_lookup(language, child, cover, parent, work), work))
            if not choices:
                return
            menus.append(choices)
        for choice in product(*menus):
            work.take(len(state))
            yield tuple(a for a, _ in choice), tuple(b for _, b in choice)

    def branches(self, state, work):
        parent = self.cover(state)
        partitions = tuple(self.branch_partitions(state, work))
        seen = set()
        for row in partitions:
            # Make the orientation independent of the order of the atoms.
            anchor = next(index for index, port in enumerate(row) if port & (parent & -parent))
            parts = (row[anchor], *row[:anchor], *row[anchor + 1:])
            for cover in _port_splits(parts, (1 << len(parts)) - 1, parent, work):
                if len(partitions) > 1:
                    if cover in seen:
                        continue
                    if len(seen) == self.index_cap:
                        raise _Cap('index_cap')
                    seen.add(cover)
                yield from self.branches_for(state, cover, work)


def intersect_language(named, languages, *, index_cap=50_000):
    """Synchronize separate projections on the same rooted topology."""
    if type(index_cap) is not int or index_cap < 0:
        raise ValueError('invalid per-cell product index cap')
    return _Intersection(named, tuple(languages), index_cap)


class _Cap(Exception):
    pass


class _Attained(Exception):
    pass


def _attachment(mask, left, right):
    compatible = (left[0] & right[0]) | (left[1] & right[1]) | (left[2] & right[2]) | (left[3] & right[3])
    return (mask ^ compatible).bit_count()


class _ScaffoldOutside(OutsideDemand):
    """Meter the existing palette outside relaxation before retaining rows."""

    def __init__(self, basis, language, words, work):
        children = language.children
        count = len(basis.terminals) + sum(1 + len(pieces) for pieces in children.values())
        work.take(30 * words * count)
        super().__init__(basis.terminals, basis.reference, basis.all_sites, children)
        self.language, self.words, self.work = language, words, work
        # Prepare in dependency order to keep Python recursion out of the
        # potentially deep scaffold even when the scoring chart is capped.
        ordered = sorted(children, key=int.bit_count)
        for cover in ordered:
            self._inside(cover)
        for cover in reversed(ordered):
            pieces = children[cover]
            incoming = language.parents.get(cover)
            if incoming is not None:
                work.take(30 * words * (1 + len(children[incoming])))
            self.region(cover, pieces)

    def lower(self, basis):
        self.work.take(self.words)
        cost, row = self._inside(basis.full).value()
        return cost + _attachment(basis.all_sites, row, basis.reference)

    def message(self, state):
        if state in self.language.children:
            region = self._regions[state]
            return region.message((1 << len(self.language.children[state])) - 1)
        owner, subset = self.language.local(state, self.work)
        self.work.take(30 * self.words * (1 + len(self.language.children[owner]) - subset.bit_count()))
        return self._regions[owner].message(subset)


class _MeteredPruner(PrejoinPruner):
    def __init__(self, all_sites, cutoff, words, work, cache_rows):
        super().__init__(all_sites, cutoff, cache_rows=cache_rows)
        self.words, self.meter = words, work

    def _take(self, amount=1):
        self.meter.take(self.words * amount)
        super()._take(amount)


@dataclass
class _Frame:
    state: object
    branches: object
    cover: int
    exterior: tuple | None
    rows: dict = field(default_factory=dict)
    dominators: list = field(default_factory=list)
    pending: tuple | None = None


class _Chart:
    def __init__(self, basis, language, cutoff, work, production_cap, join_cap, row_cap,
                 cell_cap, dominance, find_any, outside):
        self.basis, self.language, self.cutoff, self.work = basis, language, cutoff, work
        self.production_cap, self.join_cap, self.row_cap, self.cell_cap = production_cap, join_cap, row_cap, cell_cap
        self.dominance, self.find_any = dominance, find_any
        self.words = max(1, (basis.all_sites.bit_length() + 63) // 64)
        self.outside = self.pruner = None
        self.use_outside = outside
        self.tables = {}
        self.best = None
        self.root_lower = None
        self.cells = self.productions = self.joins = self.rows = self.reused = self.pruned = self.dominated = 0
        self.maximum_frontier = 0
        self.open_cover = 0

    def _consider(self, profile, cost):
        price = cost + _attachment(self.basis.all_sites, profile, self.basis.reference)
        if self.cutoff is not None and price > self.cutoff:
            return
        if self.best is None or price < self.best:
            self.best = price
        if self.find_any:
            raise _Attained

    def _admit(self):
        if self.rows == self.row_cap:
            raise _Cap('row_cap')
        self.rows += 1

    def _start(self, state):
        self.work.take()
        cover = self.language.cover(state)
        self.open_cover = cover
        if type(cover) is not int or cover <= 0 or cover & ~self.basis.full:
            raise ValueError('language state has an invalid named cover')
        if self.cells == self.cell_cap:
            raise _Cap('cell_cap')
        self.cells += 1
        if not cover & (cover - 1):
            profile = self.basis.terminals[cover.bit_length() - 1]
            self._admit()
            self.tables[state] = {profile: 0}
            self.maximum_frontier = max(self.maximum_frontier, 1)
            if state == self.language.root:
                self.work.take(self.words)
                self._consider(profile, 0)
            return None
        exterior = None
        if self.cutoff is not None:
            if state == self.language.root:
                exterior = 0, self.basis.reference
            elif self.outside is not None:
                exterior = self.outside.message(state)
        return _Frame(state, iter(self.language.branches(state, self.work)), cover, exterior)

    def _join(self, frame, first, second):
        if not first or not second:
            return
        if self.pruner is None:
            pairs = ((left, cost_a, right, cost_b) for left, cost_a in first.items() for right, cost_b in second.items())
        else:
            pairs = self.pruner.pairs(first, second, frame.exterior)
        for a, cost_a, b, cost_b in pairs:
            if self.joins == self.join_cap:
                raise _Cap('join_cap')
            self.work.take(self.words)
            self.joins += 1
            shared = tuple(a[i] & b[i] for i in range(4))
            clash = self.basis.all_sites ^ (shared[0] | shared[1] | shared[2] | shared[3])
            cost = cost_a + cost_b + clash.bit_count()
            if self.cutoff is not None and cost > self.cutoff:
                self.pruned += 1
                continue
            masks = tuple(shared[i] | ((a[i] | b[i]) & clash) for i in range(4))
            if frame.state == self.language.root:
                self._consider(masks, cost)
                continue
            previous = frame.rows.get(masks)
            if previous is not None and previous <= cost:
                continue
            dominated = False
            for prior, other in frame.dominators:
                if prior > cost:
                    break
                self.work.take(self.words)
                extra = ((masks[0] & ~other[0]) | (masks[1] & ~other[1]) |
                         (masks[2] & ~other[2]) | (masks[3] & ~other[3]))
                if prior + extra.bit_count() <= cost:
                    dominated = True
                    self.dominated += 1
                    break
            if dominated:
                continue
            if previous is None:
                self._admit()
            frame.rows[masks] = cost
            self.maximum_frontier = max(self.maximum_frontier, len(frame.rows))
            if self.dominance and (len(frame.dominators) < self.dominance or cost < frame.dominators[-1][0]):
                self.work.take(1 + len(frame.dominators))
                frame.dominators.append((cost, masks))
                frame.dominators.sort()
                del frame.dominators[self.dominance:]

    def run(self):
        if self.cutoff is not None:
            if self.use_outside and isinstance(self.language, _Scaffold) and self.language.children:
                self.outside = _ScaffoldOutside(self.basis, self.language, self.words, self.work)
                self.root_lower = self.outside.lower(self.basis)
                if self.root_lower > self.cutoff:
                    return
            self.pruner = _MeteredPruner(self.basis.all_sites, self.cutoff, self.words, self.work,
                                         min(self.row_cap, 65_536))
            self.pruner.begin_region()
        root = self._start(self.language.root)
        if root is None:
            return
        stack = [root]
        while stack:
            frame = stack[-1]
            self.open_cover = frame.cover
            if frame.pending is None:
                frame.pending = next(frame.branches, None)
                if frame.pending is None:
                    self.tables[frame.state] = frame.rows
                    stack.pop()
                    continue
                if self.productions == self.production_cap:
                    raise _Cap('production_cap')
                self.work.take()
                self.productions += 1
                left, right = map(self.language.cover, frame.pending)
                if (left <= 0 or right <= 0 or left & right or left | right != frame.cover):
                    raise ValueError('binary production must partition its named cover')
            for child in frame.pending:
                if child not in self.tables:
                    nested = self._start(child)
                    if nested is not None:
                        stack.append(nested)
                        break
                else:
                    self.reused += 1
            else:
                self._join(frame, *(self.tables[child] for child in frame.pending))
                frame.pending = None


def score_full_language(basis, language, cutoff, work, *, production_cap=3_000_000, join_cap=1_000_000,
                        row_cap=50_000, cell_cap=50_000, dominance=8, exact=None, find_any=False, outside=True):
    """Price a complete covering or exact grammar, without materializing trees.

    ``minimum`` is present only for a sealed exact result. ``score`` is an
    attained number in an exact language, while ``cover_minimum`` describes
    an exhausted covering grammar. Caller-owned proof receipts establish
    that this grammar covers the intended global cutoff scope.
    """
    if (any(type(cap) is not int or cap < 0 for cap in (production_cap, join_cap, row_cap, cell_cap, dominance)) or
            (cutoff is not None and (type(cutoff) is not int or cutoff < 0)) or (find_any and cutoff is None) or
            (exact is not None and type(exact) is not bool)):
        raise ValueError('invalid chart cutoff or allowance')
    start = work.left
    if exact is None:
        exact = getattr(language, 'exact', False)
    chart = _Chart(basis, language, cutoff, work, production_cap, join_cap, row_cap, cell_cap,
                   dominance, find_any, outside)
    exhausted = False
    try:
        count = len(basis.terminals)
        work.take(chart.words * (count + 1))
        if not count or basis.full != (1 << count) - 1 or basis.all_sites < 0:
            raise ValueError('invalid named scoring universe')
        for profile in (*basis.terminals, basis.reference):
            covered = 0
            if len(profile) != 4:
                raise ValueError('observations must have four state planes')
            for mask in profile:
                if type(mask) is not int or mask < 0 or mask & covered:
                    raise ValueError('observed state planes must be disjoint')
                covered |= mask
            if covered != basis.all_sites:
                raise ValueError('state planes must cover every original column')
        if getattr(language, 'named', basis.full) != basis.full:
            raise ValueError('language and original observations disagree')
        if not language.complete:
            status = 'incomplete_language'
        elif language.root is None:
            status, exhausted = 'empty', True
        else:
            if language.cover(language.root) != basis.full:
                raise ValueError('language root and original observations disagree')
            chart.run()
            exhausted = True
            if chart.best is None:
                status = 'empty' if cutoff is None else 'excluded'
            else:
                status = 'attained' if exact else 'relaxed_survivor'
    except _Attained:
        status = 'attained' if exact else 'relaxed_survivor'
    except _Cap as stop:
        status = str(stop)
    except ReplayLimit as stop:
        status = getattr(stop, 'reason', 'work_cap')

    feasible = exact and chart.best is not None
    return dict(status=status, complete=exhausted or status in ('attained', 'relaxed_survivor'), exhausted=exhausted,
                excluded=status in ('excluded', 'empty'), attained=feasible, exact=exact, cutoff=cutoff,
                minimum=chart.best if feasible and exhausted else None, score=chart.best if feasible else None,
                cover_minimum=chart.best if exhausted else None,
                root_lower=chart.root_lower, cells=chart.cells, productions=chart.productions,
                numeric_joins=chart.joins, rows=chart.rows, maximum_frontier=chart.maximum_frontier,
                cache_hits=chart.reused, high_inside_pruned=chart.pruned, dominated=chart.dominated,
                open_cell=hex(chart.open_cover), work=start - work.left,
                pruning=chart.pruner.metrics() if chart.pruner is not None else None,
                outside=chart.outside.stats() if chart.outside is not None else None)
