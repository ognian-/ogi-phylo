"""Opt-in local connector repair for one immutable, checked exterior.

Masks belong to original columns. Atom numbers are *local* to one opening,
never grammar node IDs. This module has no publication or pruning authority
outside the single fixed skeleton passed to it.
"""

from collections import defaultdict
from dataclasses import dataclass
from heapq import heapify, heappop, heappush
from itertools import chain, combinations

BASES = (1, 2, 4, 8)
HITS = sorted(range(1, 16), key=int.bit_count)


@dataclass(frozen=True)
class RepairPolicy:
    """With wide=True run only an *additional* depth-3 pass at debit 9–20."""

    replacement: bool = True
    repair_only: bool = False
    wide: bool = False
    chains: bool = False
    paired: bool = True
    resolve: bool = True
    work_limit: int = 20_000_000
    max_expansions: int = 4096
    archive_limit: int = 16
    # Extra exploratory variants. Each is disabled in the direct control.
    loss_rows: int = 1

    def __post_init__(self):
        if self.repair_only and not self.replacement:
            raise ValueError("repair-only requires replacement")
        if self.chains and not self.wide:
            raise ValueError("the chain filter requires a wide pass")
        if not self.replacement and not self.wide:
            raise ValueError("omit the repair policy to run unchanged paid pairs")
        for value in (
            self.work_limit,
            self.max_expansions,
            self.loss_rows,
            self.archive_limit,
        ):
            if type(value) is not int or value < 1:
                raise ValueError("repair budgets must be positive integers")


class Cap(Exception):
    """Stop only replacement work. Paid pair search retains the outer budget."""


class Budget:
    """Replacement charges also consume the worker's aggregate meter."""

    def __init__(self, meter, policy):
        self.meter = meter
        self.policy = policy
        self.spent = 0

    def add(self, name, amount=1):
        if self.spent + amount > self.policy.work_limit:
            raise Cap("repair_work_cap")
        self.meter.add(name, amount)
        self.spent += amount


def clades(shape):
    result = set()

    def visit(node):
        if type(node) is int:
            cover = 1 << node
        else:
            cover = 0
            for child in node:
                part = visit(child)
                if cover & part:
                    raise ValueError("overlapping child covers")
                cover |= part
        result.add(cover)
        return cover

    full = visit(shape)
    if full != (1 << full.bit_count()) - 1:
        raise ValueError("incomplete atom numbering")
    return result, full


def compatible(x, y):
    return x & y in (0, x, y)


def domains(masks, outside, budget):
    """A one-change side must contain every atom refusing the near state.

    The far state must be allowed by every selected atom. Include singleton
    and full sides to recognize old one-change witnesses on terminal edges.
    """
    budget.add("repair_interval_inputs", 4 * len(masks) + 12)
    full = (1 << len(masks)) - 1
    allowed = {
        b: sum(1 << i for i, mask in enumerate(masks) if mask & b) for b in BASES
    }
    intervals = set()
    for b in BASES:
        if not outside & b:
            continue
        required = full ^ allowed[b]
        if not required:
            return set()
        for far in BASES:
            if b != far and not required & ~allowed[far]:
                intervals.add((required, allowed[far]))
    if (
        sum(1 << (hi ^ lo).bit_count() for lo, hi in intervals)
        > budget.policy.max_expansions
    ):
        raise Cap("repair_interval_cap")
    choices = set()
    for lo, hi in sorted(intervals):
        optional = hi ^ lo
        extra = optional
        while True:
            budget.add("repair_expansions")
            choices.add(lo | extra)
            if not extra:
                break
            extra = (extra - 1) & optional
    return choices


def skeleton(keep, budget):
    """Input contains all singleton covers and the root. Bottom-up output."""
    covers = sorted(keep, key=lambda x: (x.bit_count(), x))
    children = defaultdict(list)
    for i, child in enumerate(covers[:-1]):
        for parent in covers[i + 1 :]:
            budget.add("repair_ancestry")
            if parent & child == child:
                children[parent].append(child)
                break
    return [(v, children[v]) for v in covers if v in children]


def complete(branches, budget):
    """Keep the skeleton and greedily join the two smallest free parts."""
    built = {}
    for parent, kids in branches:
        budget.add("repair_completion", len(kids))
        pending = [(x.bit_count(), x, built.get(x, x.bit_length() - 1)) for x in kids]
        heapify(pending)
        while len(pending) > 1:
            a, x, left = heappop(pending)
            b, y, right = heappop(pending)
            pair = (left, right) if x < y else (right, left)
            heappush(pending, (a + b, x | y, pair))
        built[parent] = pending[0][2]
    return built[branches[-1][0]]


def refinement(branches, masks, outside, budget):
    """Exact minimum for this one original over refinements of a skeleton."""
    states = {1 << i: mask for i, mask in enumerate(masks)}
    value = 0
    for parent, kids in branches:
        budget.add("repair_hitting_rows", len(kids))
        # At minimum cost the root may use any state in a minimum hitting set.
        allowed = 0
        size = 5
        for hit in HITS:
            if hit.bit_count() > size:
                break
            if all(states[k] & hit for k in kids):
                size = hit.bit_count()
                allowed |= hit
        states[parent] = allowed
        value += size - 1
    value += int(not states[branches[-1][0]] & outside)
    return value, states


def resolve(keep, branches, states, outside, budget):
    """Realize the minimum price of one original and retain all required clades."""
    result = set(keep)
    desired = {branches[-1][0]: outside}
    for parent, kids in reversed(branches):
        budget.add("repair_trace", len(kids))
        root = states[parent] & desired[parent] or states[parent]
        root &= -root
        hit = next(s for s in HITS if s & root and all(s & states[k] for k in kids))
        groups = defaultdict(int)
        for k in kids:
            allowed = states[k] & hit
            chosen = root if root & allowed else allowed & -allowed
            desired[k] = chosen
            groups[chosen] |= k
        result.update(c for val, c in groups.items() if val != root)
    return complete(skeleton(result, budget), budget)


def restore(keep, orig, priced, budget):
    requests = []
    for weight, options in priced:
        budget.add("repair_demand")
        if options & keep:
            continue
        old = options & orig
        if not old:
            raise ValueError("old one-change row has no supporting clade")
        candidates = []
        for x in options:
            budget.add("repair_compatibility", len(keep) + len(old))
            if all(compatible(x, c) for c in keep):
                candidates.append((min((x ^ a).bit_count() for a in old), x))
        if candidates:
            requests.append(
                (len(candidates), -weight, [x for _, x in sorted(candidates)])
            )
    for _, _, options in sorted(requests):
        if keep.isdisjoint(options):
            for x in options:
                budget.add("repair_compatibility", len(keep))
                if all(compatible(x, y) for y in keep):
                    keep.add(x)
                    break


def proposals(old, rows, budget):
    """Generate direct, restored and resolved binary layouts for an aperture.

    Rows use the tuple from adaptive_pairs.prepare. For a paid-only comparison
    pass just those rows here, but use every original in the external grader.
    """
    from .adaptive_pairs import cost

    orig, _ = clades(old)
    grouped = defaultdict(list)
    for site, masks, outside, price, flat, floor in rows:
        budget.add("repair_rows", len(masks))
        if flat > floor:  # Every connector refines the star, so equality is constant.
            grouped[masks, outside, price, floor].append(site)
    paid, seeds = [], {}
    for (masks, outside, price, floor), sites in grouped.items():
        if floor != 1:
            continue
        choices = domains(masks, outside, budget)
        if price == 1:
            paid.append((len(sites), choices))
        elif price > 1:
            for x in choices:
                seeds.setdefault(x, sites[0] + 1)
    ordered = sorted(seeds)
    sets = ((x,) for x in ordered)
    if budget.policy.paired:
        sets = chain(sets, combinations(ordered, 2))
    for forced in sets:
        budget.add("repair_seed_tests")
        if len(forced) == 2 and not compatible(*forced):
            continue
        budget.add("repair_old_clades", len(orig) * len(forced))
        keep = {x for x in orig if all(compatible(x, y) for y in forced)} | set(forced)
        originals = tuple(seeds[x] for x in forced)
        branches = skeleton(keep, budget)
        shape = complete(branches, budget)
        yield "direct", originals, shape
        size = len(keep)
        restore(keep, orig, paid, budget)
        if len(keep) > size:
            branches = skeleton(keep, budget)
            shape = complete(branches, budget)
        yield "restore", originals, shape
        if not budget.policy.resolve:
            continue
        minima = []
        floor_delta = 0
        for (masks, outside, price, _), sites in grouped.items():
            value, _ = refinement(branches, masks, outside, budget)
            floor_delta += len(sites) * (value - price)
            minima.append((value, masks, outside, sites))
        if floor_delta >= 0:
            continue
        losses = []
        for i, (value, masks, outside, sites) in enumerate(minima):
            budget.add("repair_loss_prices", len(masks))
            loss = cost(shape, masks, outside) - value
            if loss > 0:
                losses.append((-len(sites) * loss, i))
        for _, i in sorted(losses)[: budget.policy.loss_rows]:
            value, masks, outside, sites = minima[i]
            _, states = refinement(branches, masks, outside, budget)
            candidate = resolve(keep, branches, states, outside, budget)
            budget.add("repair_trace_prices", len(masks))
            if cost(candidate, masks, outside) != value:
                raise ValueError("one-row refinement price was not attained")
            yield "resolve", originals + (sites[0] + 1,), candidate
