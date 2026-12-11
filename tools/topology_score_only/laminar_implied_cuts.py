"""Propagate named cut implications from complete exact-floor projections."""

from collections import Counter
from itertools import combinations
from math import comb

from forced_block_bounds import ReplayLimit
from connector_signatures import floor_networks
from laminar_cutoff_continue import projection
from laminar_span_trees import _tree_ports, _zero_junction
from signature_case_proof import Network
from split_proof import bits, conflict


def all_spans(state, group, work, trials, *, vertex_limit=18, catalog_vertices=35_000):
    """Return all projected floor spanning shapes, or no usable table."""
    width, named = len(group.sites), state['reference_bit'] - 1
    projected = projection(state['columns'], group.sites, state['universe'], work)
    catalogue = floor_networks(projected, width, group.intrinsic, work,
                               vertex_limit=catalog_vertices, unseen_limit=8)
    report = dict(genotypes=len(projected), graphs=len(catalogue.configurations))
    if not catalogue.complete:
        return None, dict(report, status=catalogue.reason)
    spans, attempted = [], 0
    for extra in catalogue.configurations:
        vertices = len(projected) + len(extra)
        if vertices > vertex_limit:
            return None, dict(report, status='vertex_cap')
        work.take(1 + 3 * width * vertices)
        graph = Network(projected, extra, width, state['universe'])
        links = tuple((first, second) for first, adjacency in enumerate(graph.edges)
                      for second in bits(adjacency) if first < second)
        attempts = comb(len(links), vertices - 1)
        if attempted + attempts > trials:
            return None, dict(report, status='trial_cap', need_at_least=attempted + attempts)
        root = next(k for k, members in enumerate(graph.groups) if members & state['reference_bit'])
        for edges in combinations(links, vertices - 1):
            attempted += 1
            shape = _tree_ports(edges, graph.groups, root, work)
            if shape is None:
                continue
            adjacent, parents, covers = shape
            work.take(vertices)
            if any(not names and len(ports) <= 1 for names, ports in zip(graph.groups, adjacent, strict=True)):
                # Deleting an unnamed positive pendant would beat the floor.
                continue
            positive = frozenset(side for side in covers if 1 < side.bit_count() < named.bit_count()
                                 and not side & ~named)
            spans.append((positive, adjacent, parents, covers))
    return spans, dict(report, status='complete', span_rows=len(spans), edge_subsets=attempted)


def examine(universe, spans, markers, fixed, banned, work):
    """Derive facts common to all surviving candidates of one complete table."""
    required = tuple(sorted(fixed))
    surviving, mandatory = [], None
    for shape in spans:
        positive, adjacent, parents, covers = shape
        work.take(1 + len(positive))
        if positive & banned:
            continue
        for cut in required:
            work.take()
            if cut not in positive and _zero_junction(cut, adjacent, parents, covers, universe, work) is None:
                break
        else:
            surviving.append(shape)
            mandatory = positive if mandatory is None else mandatory & positive
    if not surviving:
        return dict(status='excluded', survivors=0, must=[], never=[])
    never = []
    for cut in markers:
        work.take()
        if cut in fixed or cut in banned:
            continue
        work.take(len(required))
        if any(conflict(cut, other) for other in required):
            continue
        for positive, adjacent, parents, covers in surviving:
            work.take()
            if cut in positive or _zero_junction(cut, adjacent, parents, covers, universe, work) is not None:
                break
        else:
            never.append(cut)
    return dict(status='open', survivors=len(surviving), must=sorted(mandatory - fixed), never=never)


def _proper_named(cut, named):
    return type(cut) is int and cut > 0 and (cut & ~named) == 0 and cut != named and cut.bit_count() > 1


def _markers(state, named, selected, work):
    if selected is not None:
        work.take(len(selected))
        if any(not _proper_named(cut, named) for cut in selected):
            raise ValueError('invalid named marker split')
        return tuple(sorted(set(selected)))
    counts = Counter()
    for groups in state['columns'].values():
        work.take(1 + len(groups))
        if len(groups) == 2:
            cut = next(group for group in groups if not group & state['reference_bit'])
            if _proper_named(cut, named):
                counts[cut] += 1
    work.take(len(counts) * max(1, len(counts).bit_length()))
    return tuple(sorted(counts, key=lambda cut: (-counts[cut], cut)))


def _inconsistent(fixed, banned, work):
    work.take(len(fixed) + len(banned))
    if fixed & banned:
        return True
    for a, b in combinations(sorted(fixed), 2):
        work.take()
        if conflict(a, b):
            return True
    return False


def implied_cuts(state, budgets, work, *, markers=None, rounds=4, trials=100_000,
                 vertex_limit=18, catalog_vertices=35_000):
    """Propagate complete projection tables inside an independently checked scope.

    A caller admits a projection only with a checked original-coordinate
    score pinned at its intrinsic floor. Each retained shape supplies its
    compulsory positive cuts, and every true required cut must be possible
    at an edge or zero junction. These necessary checks relax forbidden
    zero refinements. A capped table yields no deductions. A work or round
    cap leaves earlier completed deductions valid without sealing a fixed
    point. The result is conditional on the supplied checked scope.
    """
    if (any(type(cap) is not int or cap < 0 for cap in (rounds, trials, catalog_vertices)) or
            type(vertex_limit) is not int or vertex_limit < 1):
        raise ValueError('invalid implied-cut allowance')
    reference = state['reference_bit']
    if (type(reference) is not int or reference < 2 or reference & (reference - 1) or
            state['universe'] != 2 * reference - 1):
        raise ValueError('invalid named observation universe')
    named = reference - 1
    fixed, banned = set(state['required']), set(state['forbidden'])
    if any(not _proper_named(cut, named) for cut in fixed | banned):
        raise ValueError('scope contains an invalid named split')
    start = work.left
    offers, tables, checked = [], [], []
    offered = 0
    prepared = False

    def report(status, fixed_point=False, excluded=False):
        return dict(status=status, complete=fixed_point or excluded, excluded=excluded,
                    all_groups_complete=prepared and len(offers) == offered and len(tables) == offered,
                    required=tuple(sorted(fixed)), forbidden=tuple(sorted(banned)),
                    tables=offers, checked=checked, work=start - work.left)

    try:
        if _inconsistent(fixed, banned, work):
            return report('inconsistent_scope', excluded=True)
        proposed = {}
        for row in budgets:
            work.take()
            if not (1 < len(row.sites) <= 32 and row.lower == row.maximum == row.intrinsic):
                continue
            if (any(type(value) is not int or value < 0 for value in (row.intrinsic, row.lower, row.maximum)) or
                    len(row.sites) != len(set(row.sites)) or
                    any(type(site) is not int or site not in state['columns'] for site in row.sites)):
                raise ValueError('invalid checked original-coordinate floor')
            proposed.setdefault((row.sites, row.intrinsic), row)
        cuts = _markers(state, named, markers, work) if proposed else ()
        choices = sorted(proposed.values(), key=lambda row: (len(row.sites), row.intrinsic, row.sites))
        offered = len(choices)
        prepare_capped = False
        for row in choices:
            before = work.left
            try:
                spans, detail = all_spans(state, row, work, trials, vertex_limit=vertex_limit,
                                          catalog_vertices=catalog_vertices)
            except ReplayLimit:
                spans, detail = None, dict(status='work_cap')
            offers.append(dict(labels=row.labels, sites=row.sites, floor=row.intrinsic,
                               work=before-work.left, **detail))
            if spans is not None:
                tables.append((row, spans))
            elif detail['status'] == 'work_cap':
                prepare_capped = True
                break
        prepared = not prepare_capped
        if not tables:
            return report('work_cap' if prepare_capped else 'no_complete_floor',
                          fixed_point=not choices)
        for index in range(rounds):
            changed = 0
            for row, spans in tables:
                before = work.left
                proof = examine(state['universe'], spans, cuts, fixed, banned, work)
                checked.append(dict(round=index, labels=row.labels, sites=row.sites,
                                    work=before-work.left, **proof))
                if proof['status'] == 'excluded':
                    return report('excluded', excluded=True)
                fixed.update(proof['must'])
                banned.update(proof['never'])
                added = len(proof['must']) + len(proof['never'])
                changed += added
                if added and _inconsistent(fixed, banned, work):
                    return report('inconsistent_implications', excluded=True)
            if not changed:
                return report('work_cap' if prepare_capped else 'fixed_point',
                              fixed_point=not prepare_capped)
        return report('work_cap' if prepare_capped else 'round_cap')
    except ReplayLimit:
        return report('work_cap')
