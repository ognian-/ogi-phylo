"""Exact cutoff pruning for score-only joins under an outside relaxation."""

from bisect import bisect_right
from collections import OrderedDict
from dataclasses import dataclass
from operator import itemgetter


class PruningCap(Exception):
    pass


_cost = itemgetter(1)


def _attachment_base(left, outside):
    shared = tuple(a & b for a, b in zip(left, outside, strict=True))
    compatible = shared[0] | shared[1] | shared[2] | shared[3]
    offered = tuple(a | b for a, b in zip(left, outside, strict=True))
    return shared, compatible, offered


def _attachment(all_sites, base, right):
    shared, compatible, offered = base
    b0, b1, b2, b3 = right
    triple = (shared[0] & b0) | (shared[1] & b1) | (shared[2] & b2) | (shared[3] & b3)
    pair = compatible | (offered[0] & b0) | (offered[1] & b1) | (offered[2] & b2) | (offered[3] & b3)
    return (all_sites ^ triple).bit_count() + (all_sites ^ pair).bit_count()


def attachment_lower(all_sites, left, right, outside):
    """Sum the minimum number of mask violations across the three edges.

    At a site a state incurs zero violations if all three masks contain it.
    With no triple intersection, one violation suffices if any pair intersects.
    Otherwise two violations are necessary because each mask is nonempty.
    """
    return _attachment(all_sites, _attachment_base(left, outside), right)


@dataclass(slots=True)
class _SiblingIndex:
    frontier: dict
    minimum: int
    ordered: list | None = None
    slabs: list | None = None
    rows: int = 1


class PrejoinPruner:
    """Yield the input pairs whose certified cut price can reach the cutoff.

    Profiles consist of four bitplanes within all_sites. The outside price
    supplies a scalar lower bound and four masks for the parent state, or
    None when no exterior lower bound is available. The cutoff is inclusive.
    """

    def __init__(self, all_sites, cutoff, chunk_size=32, probe_cap=None, *, mode='group', cache_rows=65_536):
        if mode not in ('cost', 'demand', 'group') or chunk_size < 1 or cache_rows < 0:
            raise ValueError('invalid prejoin pruning settings')
        if probe_cap is not None and probe_cap < 0:
            raise ValueError('negative pruning work cap')
        self.all_sites = all_sites
        self.cutoff = cutoff
        self.chunk_size = chunk_size
        self.probe_cap = probe_cap
        self.mode = mode
        self.cache_limit = cache_rows
        self.cache = None
        self.cache_rows = 0
        self.cache_peak_rows = 0
        self.cache_regions = 0
        self.cache_summary_hits = 0
        self.cache_index_hits = 0
        self.cache_index_misses = 0
        self.cache_evictions = 0
        self.binary_joins = 0
        self.pair_domain = 0
        self.pair_passed = 0
        self.pair_skipped_scalar = 0
        self.pair_skipped_suffix = 0
        self.pair_skipped_group = 0
        self.pair_skipped_exact = 0
        self.minimum_rows = 0
        self.minimum_stops = 0
        self.scalar_prefix_checks = 0
        self.scalar_searches = 0
        self.suffix_probes = 0
        self.group_probes = 0
        self.exact_probes = 0
        self.sibling_sorted_rows = 0
        self.slab_union_rows = 0
        self.work = 0

    def begin_region(self):
        """Enable index reuse for sealed frontier dictionaries in this region."""
        self.end_region()
        if self.cache_limit:
            self.cache = OrderedDict()
            self.cache_regions += 1

    def end_region(self):
        self.cache = None
        self.cache_rows = 0

    def _take(self, amount=1):
        after = self.work + amount
        if self.probe_cap is not None and after > self.probe_cap:
            raise PruningCap('pruning_cap')
        self.work = after

    def _remember(self, entry, rows):
        if self.cache is None or rows > self.cache_limit:
            return False
        self._take()
        identity = id(entry.frontier)
        previous = self.cache.pop(identity, None)
        if previous is not None:
            self.cache_rows -= previous.rows
        while self.cache_rows + rows > self.cache_limit:
            self._take()
            _, retired = self.cache.popitem(last=False)
            self.cache_rows -= retired.rows
            self.cache_evictions += 1
        entry.rows = rows
        self.cache[identity] = entry
        self.cache_rows += rows
        self.cache_peak_rows = max(self.cache_peak_rows, self.cache_rows)
        return True

    def _minimum(self, frontier):
        if self.cache is not None:
            self._take()
            identity = id(frontier)
            entry = self.cache.get(identity)
            if entry is not None:
                self.cache_summary_hits += 1
                self.cache.move_to_end(identity)
                return entry
        self._take(len(frontier))
        self.minimum_rows += len(frontier)
        entry = _SiblingIndex(frontier, min(frontier.values()))
        self._remember(entry, 1)
        return entry

    def _index(self, entry):
        if entry.ordered is not None:
            self.cache_index_hits += 1
            return entry.ordered, entry.slabs
        width = len(entry.frontier)
        self._take(width * width.bit_length())
        self.cache_index_misses += 1
        self.sibling_sorted_rows += width
        ordered = sorted(entry.frontier.items(), key=_cost)
        slabs = self._slabs(ordered) if self.mode == 'group' and width > 1 else None
        # A slab holds two four-plane summaries, counted as two rows.
        rows = 1 + width + (2 * len(slabs) if slabs is not None else 0)
        if self._remember(entry, rows):
            entry.ordered, entry.slabs = ordered, slabs
        return ordered, slabs

    def _slabs(self, ordered):
        # All rows in the slab (or remaining suffix) are coordinatewise
        # contained in its union. Enlarging one of the three masks can
        # only lower the attachment cost, even if a union is unrealizable.
        slabs = []
        suffix = (0, 0, 0, 0)
        for start in reversed(range(0, len(ordered), self.chunk_size)):
            end = min(start + self.chunk_size, len(ordered))
            self._take(end - start + 1)
            self.slab_union_rows += end - start
            m0 = m1 = m2 = m3 = 0
            for index in range(start, end):
                a, c, g, t = ordered[index][0]
                m0 |= a
                m1 |= c
                m2 |= g
                m3 |= t
            union = (m0, m1, m2, m3)
            s0, s1, s2, s3 = suffix
            suffix = (m0 | s0, m1 | s1, m2 | s2, m3 | s3)
            slabs.append((start, end, union, suffix, union != suffix))
        slabs.reverse()
        return slabs

    def pairs(self, first, second, outside=None):
        self.binary_joins += 1
        domain = len(first) * len(second)
        self.pair_domain += domain
        if not first or not second:
            return
        if len(first) > len(second):
            first, second = second, first
        if outside is None:
            outside = (0, (self.all_sites,) * 4)
        outside_cost, outside_masks = outside
        available = self.cutoff - outside_cost
        lowest_left = self._minimum(first).minimum
        sibling = self._minimum(second)
        self._take()
        if lowest_left + sibling.minimum > available:
            self.minimum_stops += 1
            self.pair_skipped_scalar += domain
            return
        ordered, slabs = self._index(sibling)
        width = len(ordered)
        comparison_bound = width.bit_length()
        highest_right = ordered[-1][1]
        use_masks = self.mode != 'cost'
        for left, cost_left in first.items():
            remaining = available - cost_left
            self._take()
            self.scalar_prefix_checks += 1
            if remaining < sibling.minimum:
                self.pair_skipped_scalar += width
                continue
            if remaining >= highest_right:
                end = width
            else:
                self._take(comparison_bound)
                self.scalar_searches += 1
                end = bisect_right(ordered, remaining, key=_cost)
            self.pair_skipped_scalar += width - end
            base = _attachment_base(left, outside_masks) if use_masks else None
            if slabs is None:
                yield from self._pairs_in(left, cost_left, base, remaining, ordered, 0, end)
                continue
            for start, stop, masks, suffix, tighter in slabs:
                if start >= end:
                    break
                allowance = remaining - ordered[start][1]
                self._take()
                self.suffix_probes += 1
                if _attachment(self.all_sites, base, suffix) > allowance:
                    self.pair_skipped_suffix += end - start
                    break
                upto = min(stop, end)
                if tighter and upto > start + 1:
                    self._take()
                    self.group_probes += 1
                    if _attachment(self.all_sites, base, masks) > allowance:
                        self.pair_skipped_group += upto - start
                        continue
                yield from self._pairs_in(left, cost_left, base, remaining, ordered, start, upto)

    def _pairs_in(self, left, cost_left, base, remaining, ordered, start, end):
        for index in range(start, end):
            right, cost_right = ordered[index]
            if base is not None:
                self._take()
                self.exact_probes += 1
                if _attachment(self.all_sites, base, right) > remaining - cost_right:
                    self.pair_skipped_exact += 1
                    continue
            self.pair_passed += 1
            yield left, cost_left, right, cost_right

    def metrics(self):
        settled = (self.pair_passed + self.pair_skipped_scalar + self.pair_skipped_suffix
                   + self.pair_skipped_group + self.pair_skipped_exact)
        return dict(pruning_mode=self.mode, pruning_work=self.work, pruning_binary_joins=self.binary_joins,
                    pair_domain=self.pair_domain, pair_passed=self.pair_passed,
                    pair_skipped_scalar=self.pair_skipped_scalar, pair_skipped_suffix=self.pair_skipped_suffix,
                    pair_skipped_group=self.pair_skipped_group, pair_skipped_exact=self.pair_skipped_exact,
                    pair_unprocessed=self.pair_domain - settled, scalar_searches=self.scalar_searches,
                    suffix_probes=self.suffix_probes, group_probes=self.group_probes,
                    exact_probes=self.exact_probes, sibling_sorted_rows=self.sibling_sorted_rows,
                    slab_union_rows=self.slab_union_rows, minimum_rows=self.minimum_rows,
                    minimum_stops=self.minimum_stops, scalar_prefix_checks=self.scalar_prefix_checks,
                    sibling_cache_rows=self.cache_rows, sibling_cache_peak_rows=self.cache_peak_rows,
                    sibling_cache_limit=self.cache_limit, sibling_cache_regions=self.cache_regions,
                    sibling_summary_hits=self.cache_summary_hits, sibling_index_hits=self.cache_index_hits,
                    sibling_index_misses=self.cache_index_misses, sibling_cache_evictions=self.cache_evictions)
