"""Finite projected genotype and attachment covers through a checked cutoff.

Unit subdivision and zero contraction leave s + 1 occurrences at score s.
Identifying equal genotypes gives a connected graph on s + 1 - r distinct
vertices when r occurrences repeat. A spanning tree of this graph proves
r <= s - floor. We enumerate connected distinct supports and then all their
repeat allocations. Equal genotype occurrences have separate node IDs and
no mutual unit edge. Each named observation chooses one zero attachment to
an occurrence of its own genotype.

A cap leaves the affected score open. Minimum-score mode keeps only
states observed in named terminals or the fixed reference. For each
coordinate, replacing every unobserved state by one observed state is
nonexpansive and preserves the observations. A minimum assignment of a
fixed named topology therefore has an observed-state assignment of the
same score. Subdividing its unit changes needs only those states.

At the intrinsic floor no literal support uses an unobserved state.
Choose any path in a realizing spanning tree from an unobserved state
to an observed state in that coordinate. Replace all unobserved states
by the first observed state on the path. This makes its entering step
free and contradicts the floor. The observed-state floor archive is
therefore also complete for both above-floor search modes.

"""

from collections import Counter
from dataclasses import dataclass
from fractions import Fraction
from itertools import combinations_with_replacement
from math import floor as rational_floor

from connector_signatures import SearchLimit, floor_networks
from exact_connectors import (ConnectorTrial, VertexLimit, axes_for, contracted_graph,
                              cutoff_catalog, neighbors, observed_components)
from near_floor_signatures import enumerate_distinct
from replay import ReplayLimit
from signature_case_proof import Network
from split_proof import bits


@dataclass(frozen=True)
class OccurrenceNetwork:
    """An occurrence-indexed unit graph with one fixed name placement."""

    score: int
    genomes: tuple[int, ...]
    groups: tuple[int, ...]
    edges: tuple[int, ...]
    universe: int

    @property
    def reference_bit(self):
        return 1 << (self.universe.bit_length() - 1)

    @property
    def unknown(self):
        return sum(1 << i for i, mask in enumerate(self.groups) if not mask)

    @property
    def repeated(self):
        return len(self.genomes) - len(set(self.genomes))


@dataclass(frozen=True)
class AttachmentFamily:
    """Numeric graph and named atoms permitted at its occurrence ports."""

    score: int
    genomes: tuple[int, ...]
    # One row per distinct genotype. Names may be empty for an unseen row.
    # A name may attach to any one of this row's occurrence indices.
    attachments: tuple[tuple[int, tuple[int, ...]], ...]
    edges: tuple[int, ...]
    universe: int

    def networks(self, work, *, placement_limit=20_000):
        """Expand placements up to permutations of equal-genotype IDs.

        The fixed reference and other names are ordinary disjoint bits.
        Pin one name to the first occurrence of each repeated observed
        genotype. Clone IDs are exchangeable before names are assigned,
        so this never removes a named topology. Other occurrences may
        have no name attachments.
        """
        if type(placement_limit) is not int or placement_limit < 0:
            raise ValueError('invalid placement allowance')
        placed = [0] * len(self.genomes)
        pending = []
        opened = {}
        reference = 1 << (self.universe.bit_length() - 1)
        for names, ids in self.attachments:
            work.take(1 + len(ids))
            if len(ids) == 1:
                placed[ids[0]] = names
            elif names:
                first = reference if names & reference else names & -names
                placed[ids[0]] = first
                opened[ids[0]] = 1
                for index in bits(names ^ first):
                    work.take()
                    pending.append((1 << index, ids))

        # Canonicalize further occupied clones by first named attachment.
        # The explicit stack can handle large repeated named masks.
        next_index = [0] * len(pending)
        previous = [0] * len(pending)
        depth = emitted = 0
        while depth >= 0:
            work.take()
            if depth == len(pending):
                if emitted == placement_limit:
                    raise SearchLimit('placement_cap')
                work.take(len(placed))
                emitted += 1
                yield OccurrenceNetwork(self.score, self.genomes, tuple(placed), self.edges, self.universe)
            else:
                name, ids = pending[depth]
                choice, used = next_index[depth], opened[ids[0]]
                if choice < len(ids) and choice <= used:
                    next_index[depth] += 1
                    previous[depth] = used
                    placed[ids[choice]] |= name
                    opened[ids[0]] = max(used, choice + 1)
                    depth += 1
                    continue
                next_index[depth] = 0
            depth -= 1
            if depth >= 0:
                name, ids = pending[depth]
                placed[ids[next_index[depth] - 1]] ^= name
                opened[ids[0]] = previous[depth]


    def scope_networks(self, cells, work, *, placement_limit=20_000):
        """Yield clone occupancies for one fixed required/forbidden cut scope.

        Each signature cell consists of names with equal memberships in
        all supplied cuts. For a genotype within a cell, relabeling its
        names preserves the projected observations and every scoped cut.
        The counts at clone ports therefore cover scope existence. A
        representative is not a complete language of named topologies.
        In particular, keep these graphs out of full-column replay and
        joins with other independently placed block languages.
        """
        if type(placement_limit) is not int or placement_limit < 0:
            raise ValueError('invalid scope placement allowance')
        reference = 1 << (self.universe.bit_length() - 1)
        named = self.universe ^ reference
        covered = 0
        cells = tuple(cells)
        for cell in cells:
            work.take()
            if type(cell) is not int or cell <= 0 or cell & ~named or cell & covered:
                raise ValueError('invalid scoped name partition')
            covered |= cell
        if covered != named:
            raise ValueError('scoped name partition omits observations')

        placed = [0] * len(self.genomes)
        pending = []
        words = (self.universe.bit_length() + 63) // 64
        for names, ids in self.attachments:
            work.take(1 + len(ids))
            if len(ids) == 1:
                placed[ids[0]] = names
                continue
            pinned = reference if names & reference else names & -names
            placed[ids[0]] = pinned
            names ^= pinned
            for cell in cells:
                work.take(words)
                subset = names & cell
                if subset:
                    prefix = [0]
                    for position in bits(subset):
                        work.take(words)
                        prefix.append(prefix[-1] | 1 << position)
                    pending.append((ids, tuple(prefix)))

        def ends(prefix, count):
            yield from combinations_with_replacement(range(len(prefix)), count - 1)

        # A weak composition specifies how many members of a signature
        # are allocated to each clone. Use a single deterministic named
        # assignment for that count vector. The iterative product keeps
        # only one live iterator and representative per signature.
        choices = [ends(prefix, len(ids)) for ids, prefix in pending]
        current = [None] * len(pending)
        depth = emitted = 0
        while depth >= 0:
            work.take()
            if depth == len(pending):
                if emitted == placement_limit:
                    raise SearchLimit('scope_placement_cap')
                work.take(len(placed))
                emitted += 1
                yield OccurrenceNetwork(self.score, self.genomes, tuple(placed), self.edges, self.universe)
            else:
                ids, prefix = pending[depth]
                stops = next(choices[depth], None)
                if current[depth] is not None:
                    for index, previous in zip(ids, current[depth], strict=True):
                        work.take(words)
                        placed[index] ^= previous
                if stops is not None:
                    ends_at = (0, *stops, len(prefix) - 1)
                    next_groups = tuple(prefix[a] ^ prefix[b] for a, b in zip(ends_at, ends_at[1:]))
                    current[depth] = next_groups
                    for index, names in zip(ids, next_groups, strict=True):
                        work.take(words)
                        placed[index] |= names
                    depth += 1
                    continue
                choices[depth] = ends(prefix, len(ids))
                current[depth] = None
            depth -= 1


def scope_attachment_cells(universe, required, forbidden, work):
    """Partition ordinary named leaves by their complete scoped memberships."""
    if type(universe) is not int or universe <= 0 or universe & (universe + 1):
        raise ValueError('invalid scoped name universe')
    reference = 1 << (universe.bit_length() - 1)
    named = universe ^ reference
    cuts = set()
    for incoming in (required, forbidden):
        for cut in incoming:
            work.take()
            if type(cut) is not int or not 0 < cut < universe or cut & ~universe:
                raise ValueError('invalid scoped observation cut')
            cuts.add(cut & named)
    cells = [named] if named else []
    words = (universe.bit_length() + 63) // 64
    for cut in sorted(cuts):
        parts = []
        for cell in cells:
            work.take(words)
            for part in (cell & cut, cell & ~cut):
                if part:
                    parts.append(part)
        cells = parts
    return tuple(sorted(cells))



@dataclass(frozen=True)
class ScoreCases:
    score: int
    complete: bool
    reason: str
    networks: tuple[OccurrenceNetwork, ...]
    families: tuple[AttachmentFamily, ...]
    work: int
    explicit_placements: bool
    minimum_score: bool = False


def _family(graph, extra, universe, score, work):
    multiplicity = Counter(extra)
    expanded = []
    indices = []
    for i, genome in enumerate(graph.genomes):
        work.take(1 + multiplicity[i])
        start = len(expanded)
        expanded.extend([genome] * (1 + multiplicity[i]))
        indices.append(tuple(range(start, len(expanded))))
    masks = tuple(sum(1 << j for j in indices[i]) for i in range(len(indices)))
    edges = [0] * len(expanded)
    for i, adjacency in enumerate(graph.edges):
        work.take(1 + adjacency.bit_count() + len(indices[i]))
        peers = sum(masks[j] for j in bits(adjacency))
        for j in indices[i]:
            edges[j] = peers
    return AttachmentFamily(score, tuple(expanded), tuple(zip(graph.groups, indices, strict=True)),
                            tuple(edges), universe)


def _extend(observed, core, radius, axes, vertex_limit, work):
    """Cover every connected branch pruned after observed forest exchange."""
    support = observed | set(core)
    shell = sorted(support)
    for _ in range(radius):
        next_shell = []
        for row in shell:
            for peer in neighbors(row, axes, work):
                if peer in support:
                    continue
                if len(support) - len(observed) == vertex_limit:
                    raise VertexLimit
                support.add(peer)
                next_shell.append(peer)
        shell = next_shell
        if not shell:
            break
    return tuple(sorted(support - observed))


class _PrefixCounts(Counter):
    """Keep enumerate_distinct's existing recurrence and cap its prefixes."""

    def __init__(self, limit):
        super().__init__()
        self.limit = limit

    def __setitem__(self, key, amount):
        if key == 'prefixes' and amount > self.limit:
            raise SearchLimit('prefix_cap')
        super().__setitem__(key, amount)


def _augment_floor(observed, archive, axes, pool, vertex_limit, work):
    """Stream distinct supports that are a floor support plus one leaf."""
    for choice in archive:
        support = observed | set(choice)
        extras = set()
        for row in sorted(support):
            for peer in neighbors(row, axes, work):
                if peer in support or peer in extras:
                    continue
                work.take()
                if peer not in pool:
                    if len(pool) == vertex_limit:
                        raise VertexLimit
                    pool.add(peer)
                extras.add(peer)
        for peer in sorted(extras):
            work.take(1 + len(choice))
            yield tuple(sorted((*choice, peer)))


def _distinct(projected, width, unseen, minimum, work, *, vertex_limit, network_limit,
              prefix_limit, component_limit, observed_only, floor_archive):
    if unseen == minimum and observed_only:
        catalogue = floor_networks(projected, width, len(projected) + unseen - 1, work,
                                   vertex_limit=vertex_limit, network_limit=network_limit,
                                   prefix_limit=prefix_limit, component_limit=component_limit,
                                   unseen_limit=min(10, unseen))
        if not catalogue.complete:
            raise SearchLimit(catalogue.reason)
        return catalogue.configurations

    observed = set(projected)
    if observed_only:
        axes = axes_for(observed, width, work)
    else:
        axes = tuple((3 << shift, tuple(a << shift for a in range(4)))
                     for shift in range(0, 2 * width, 2))
    groups, owner = observed_components(observed, axes, work)
    if len(groups) > component_limit:
        raise SearchLimit('component_cap')
    if not unseen:
        if len(groups) != 1:
            return ()
        if not network_limit:
            raise SearchLimit('network_cap')
        return ((),)
    if len(groups) == 1 and not unseen - minimum:
        # The checked floor would exceed the observed connected tree.
        raise ValueError('a projected network scores below the supplied floor')

    # Exchange an observed spanning forest into any connected support.
    # After contracting it, prune unseen leaves. Each remaining unseen
    # vertex has arms to two distinct observed components. The same
    # pair-distance test as the exact-floor search covers this core with
    # budget unseen. Its cost is at least the checked floor, so at most
    # unseen - minimum pruned vertices need to be recovered by shells.
    trial = ConnectorTrial(unseen)
    core = cutoff_catalog(observed, groups, axes, vertex_limit, trial, work)
    narrow_plus_one = unseen == minimum + 1 and floor_archive is not None
    if narrow_plus_one:
        # One removable leaf spends the entire slack. Its removal gives
        # an exact floor support, so handle this class directly. A support
        # with no removable leaf is entirely in the cutoff core.
        rows = core
    else:
        rows = _extend(observed, core, unseen - minimum, axes, vertex_limit, work)
    found = set()

    def record(choice):
        if choice not in found:
            if len(found) == network_limit:
                raise SearchLimit('network_cap')
            found.add(choice)
        return None

    counts = _PrefixCounts(prefix_limit)
    if rows or not narrow_plus_one:
        graph = contracted_graph(owner, rows, axes, len(groups), trial, work)
        enumerate_distinct(rows, graph, len(groups), unseen, work, record, counts)
    if narrow_plus_one:
        for choice in _augment_floor(observed, floor_archive, axes, set(core), vertex_limit, work):
            counts['prefixes'] += 1
            record(choice)
    return tuple(sorted(found))


def iter_connector_realizations(projected, width, universe, floor, maximum, work, *,
                           vertex_limit=35_000, network_limit=20_000, prefix_limit=250_000,
                           placement_limit=20_000, component_limit=12, unseen_limit=10,
                           repeat_limit=3, normalize_floor=False, expand_placements=True,
                           minimum_score=False, stream_plus_one=False):
    """Yield one realization family per integer score, in ascending order.

    Literal mode preserves all four alleles, except that a checked
    floor may use the existing observed-allele normal form. Minimum-
    score mode covers the minimum assigned cost of every topology.
    At plus one it handles pendant extensions directly when the exact
    floor archive is complete. Literal callers may request the same
    split enumeration. Explicit name placements may be deferred.
    """
    limits = (vertex_limit, network_limit, prefix_limit, placement_limit,
              component_limit, unseen_limit, repeat_limit)
    if (type(width) is not int or not 1 <= width <= 32 or not projected or
            type(floor) is not int or floor < len(projected) - 1 or
            type(maximum) is not int or maximum < 0 or
            any(type(n) is not int or n < 0 for n in limits) or
            not 1 <= component_limit <= 12 or unseen_limit > 10 or
            any(type(flag) is not bool for flag in (minimum_score, stream_plus_one)) or
            type(universe) is not int or universe <= 0 or universe & (universe + 1)):
        raise ValueError('invalid near-floor projection or allowance')
    names = 0
    for genome, mask in projected.items():
        if (type(genome) is not int or not 0 <= genome < 1 << (2 * width) or
                type(mask) is not int or not 0 < mask <= universe or names & mask):
            raise ValueError('invalid genome or repeated named attachment')
        names |= mask
    if names != universe:
        raise ValueError('projected names do not span the fixed reference domain')

    minimum = floor + 1 - len(projected)
    catalogues = {}
    floor_key = minimum_score or normalize_floor, minimum
    for score in range(floor, maximum + 1):
        start = work.left
        families, networks = [], []
        reason = 'complete'
        try:
            for extra in range(score - floor + 1):
                if extra > repeat_limit:
                    raise SearchLimit('repeat_cap')
                unseen = score + 1 - len(projected) - extra
                if unseen > unseen_limit:
                    raise SearchLimit('unseen_cap')
                observed_only = minimum_score or (unseen == minimum and normalize_floor)
                key = observed_only, unseen
                if key not in catalogues:
                    archive = catalogues.get(floor_key) if minimum_score or stream_plus_one else None
                    catalogues[key] = _distinct(projected, width, unseen, minimum, work,
                       vertex_limit=vertex_limit, network_limit=network_limit, prefix_limit=prefix_limit,
                       component_limit=component_limit, observed_only=observed_only, floor_archive=archive)
                for connectors in catalogues[key]:
                    size = len(projected) + len(connectors)
                    work.take(size * (1 + 3 * width))
                    graph = Network(projected, connectors, width, universe)
                    if size == 1 and extra:
                        continue
                    for repeated in combinations_with_replacement(range(size), extra):
                        if len(families) == network_limit:
                            raise SearchLimit('network_cap')
                        family = _family(graph, repeated, universe, score, work)
                        families.append(family)
                        if expand_placements:
                            remaining = placement_limit - len(networks)
                            networks.extend(family.networks(work, placement_limit=remaining))
        except VertexLimit:
            reason = 'vertex_cap'
        except ReplayLimit:
            reason = 'work_cap'
        except SearchLimit as stop:
            reason = str(stop)
        yield ScoreCases(score, reason == 'complete', reason, tuple(networks), tuple(families),
                         start - work.left, expand_placements, minimum_score)


def connector_realizations(projected, width, universe, floor, maximum, work, **limits):
    """Collect all score rows while preserving the original tuple API."""
    return tuple(iter_connector_realizations(projected, width, universe, floor, maximum, work, **limits))


def weighted_slack_caps(ledger, cutoff, blocks, work, *, floors=None):
    """Derive integer upper score caps from a checked exact rational ledger.

    Each term excess and each residual original excess uses the shared
    slack above ledger.exact. Uniform exact-support terms need no site
    floor input. Checked singleton floors additionally allow containing or
    nonuniform supports and direct residual-load bounds. A cap below the
    block floor means the caller's cutoff scope is empty.
    """
    if type(cutoff) is not int or cutoff < 0:
        raise ValueError('invalid integer cutoff')
    # Ledger constructs exact from replayed nonnegative allocation and
    # verifies original-coordinate loads are at most one.
    slack = Fraction(cutoff) - ledger.exact
    if slack < 0:
        return {slot: block.lower - 1 for slot, block in enumerate(blocks)}
    floors = {} if floors is None else floors
    caps = {}
    for slot, block in enumerate(blocks):
        sites = set(block.coordinates)
        work.take(len(sites))
        if not sites or len(sites) != len(block.coordinates):
            raise ValueError('invalid checked original block')
        local = None
        for term in ledger.terms:
            work.take(1 + len(term.support))
            if not term.weight:
                continue
            support = dict(term.support)
            if not sites <= support.keys():
                continue
            share = min(support[p] for p in sites)
            if share <= 0:
                continue
            background = Fraction()
            for site, coeff in term.support:
                residue = coeff - (share if site in sites else 0)
                if residue:
                    if site not in floors:
                        break
                    background += residue * floors[site]
            else:
                value = rational_floor((term.absolute + slack / term.weight - background) / share)
                local = value if local is None else min(local, value)
        if all(site in floors for site in sites):
            share = min(Fraction(ledger.residual.get(site, 0), ledger.scale) for site in sites)
            if share:
                value = sum(floors[site] for site in sites) + rational_floor(slack / share)
                local = value if local is None else min(local, value)
        if local is not None:
            caps[slot] = local
    return caps
