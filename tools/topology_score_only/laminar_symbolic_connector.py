"""Bounded positive-root-cut connector decisions through one surplus unit."""

from collections import Counter
from itertools import combinations, product

from forced_block_bounds import ReplayLimit
from laminar_cutoff_continue import projection
from laminar_near_floor import iter_connector_realizations
from laminar_port_grammar import _biconnected
from split_proof import conflict


LIMITS = dict(scopes=64, catalog_vertices=35_000, numeric_families=20_000, prefixes=250_000,
              edge_sets=2_500_000, shapes=400_000, factor_rows=50_000, cache_rows=50_000, dpll_states=4096)


class _Cap(Exception):
    pass


def _named_scope(named, required, forbidden, work):
    required, forbidden = frozenset(required), frozenset(forbidden)
    work.take(1 + len(required) + len(forbidden))
    if any(type(cut) is not int or cut <= 0 or cut & ~named or cut == named or cut.bit_count() < 2
           for cut in required | forbidden):
        raise ValueError('scope contains an invalid proper reference-oriented clade')
    if required & forbidden:
        return required, forbidden, True
    for first, second in combinations(sorted(required), 2):
        work.take()
        if conflict(first, second):
            return required, forbidden, True
    return required, forbidden, False


def _connected(projected, width, work):
    rows = sorted(projected)
    pending = set(rows[1:])
    reached = [rows[0]]
    for genome in reached:
        for index in range(width):
            for alternate in (1, 2, 3):
                work.take()
                neighbor = genome ^ (alternate << (2 * index))
                if neighbor in pending:
                    pending.remove(neighbor)
                    reached.append(neighbor)
        if not pending:
            return True
    return False


def _attachments(family, work):
    """Pin one name at the first clone by exchangeability."""
    concrete = [0] * len(family.genomes)
    clone = None
    reference = family.universe ^ (family.universe >> 1)
    for names, ids in family.attachments:
        work.take(1 + len(ids))
        if len(ids) == 1:
            concrete[ids[0]] = names
        else:
            if len(ids) != 2 or clone is not None:
                raise ValueError('one-surplus catalogue has more than one repeated occurrence')
            anchor = reference if names & reference else names & -names
            concrete[ids[0]] = anchor
            clone = ids, names ^ anchor
    root, = (i for i, mask in enumerate(concrete) if mask & reference)
    return concrete, root, clone


def _factor_trees(family, root, work, limits, total, stats):
    options = []
    count = len(family.genomes)
    for edges in _biconnected(family.edges, root, work):
        members = {vertex for edge in edges for vertex in edge}
        trees = []
        for selected in combinations(edges, len(members) - 1):
            work.take(1 + len(members))
            if total['edge_sets'] == limits['edge_sets']:
                raise _Cap('edge_cap')
            total['edge_sets'] += 1
            stats['edge_sets'] += 1
            parents = list(range(count))

            def parent(node):
                while parents[node] != node:
                    work.take()
                    node = parents[node]
                return node

            for a, b in selected:
                left, right = parent(a), parent(b)
                if left == right:
                    break
                parents[left] = right
            else:
                if len(trees) == limits['factor_rows']:
                    raise _Cap('factor_cap')
                trees.append(selected)
        options.append(trees)
    for chosen in product(*options):
        work.take(count)
        if total['shapes'] == limits['shapes']:
            raise _Cap('shape_cap')
        total['shapes'] += 1
        stats['shapes'] += 1
        yield (edge for tree in chosen for edge in tree)


def _oriented_sides(groups, root, clone, edges, work):
    count = len(groups)
    work.take(1 + 3 * count)
    adjacent = [[] for _ in range(count)]
    for a, b in edges:
        adjacent[a].append(b)
        adjacent[b].append(a)
    parents = {root: None}
    order = [root]
    for a in order:
        for b in adjacent[a]:
            if b not in parents:
                parents[b] = a
                order.append(b)
    if len(order) != count:
        raise ValueError('factor product did not span the occurrence graph')
    fixed = groups.copy()
    tags = [0] * count
    variable = 0
    if clone is not None:
        (first, second), variable = clone
        tags[first], tags[second] = 1, 2
    for child in reversed(order[1:]):
        parent = parents[child]
        fixed[parent] |= fixed[child]
        tags[parent] |= tags[child]
    return frozenset((fixed[i] | variable, 0) if tags[i] == 3 else (fixed[i], tags[i])
                     for i in order[1:])


def _ban_index(forbidden, variable, work):
    index = {}
    for cut in forbidden:
        work.take()
        index.setdefault(cut & ~variable, []).append(cut & variable)
    return forbidden, index


def _compatible_options(cut, fixed, tag, variable):
    """A positive side can be disjoint, contained, or containing."""
    hit = cut & fixed
    inside = cut & variable
    possible = []
    if not hit:
        possible.append((0, inside))
    if hit == fixed:
        possible.append((0, variable ^ inside))
    if hit == (cut & ~variable):
        possible.append((inside, 0))
    return possible if tag == 1 else [(no, yes) for yes, no in possible]


def _has_assignment(clauses, blocked, variable, keep, work):
    """Evaluate the OR of compatible cubes per clause without storing products."""
    queue = [(0, 0)]
    visited = set()
    while queue:
        yes, no = queue.pop()
        while True:
            work.take()
            if (yes, no) in visited:
                break
            if len(visited) == keep:
                raise _Cap('dpll_cap')
            visited.add((yes, no))
            branch, forced_yes, forced_no = None, 0, 0
            for clause in clauses:
                work.take(1 + len(clause))
                choices = [(a & ~yes, b & ~no) for a, b in clause if not ((a & no) or (b & yes))]
                if (0, 0) in choices:
                    continue
                if not choices:
                    break
                a, b = choices[0]
                for pos, neg in choices[1:]:
                    a &= pos
                    b &= neg
                forced_yes |= a
                forced_no |= b
                if branch is None or len(choices) < len(branch):
                    branch = choices
            else:
                if (yes | forced_yes) & (no | forced_no):
                    break
                if forced_yes or forced_no:
                    yes |= forced_yes
                    no |= forced_no
                    continue
                if branch is None:
                    work.take(1 + len(blocked))
                    banned = sum((point & yes) == yes and not point & no for point in blocked)
                    free = (variable & ~(yes | no)).bit_count()
                    if free >= banned.bit_length():
                        return True
                else:
                    if len(queue) + len(branch) > keep:
                        raise _Cap('dpll_cap')
                    for a, b in sorted(branch, key=lambda row: ((row[0] | row[1]).bit_count(), row), reverse=True):
                        queue.append((yes | a, no | b))
            break
    return False


def _survives(required, banned, positive, variable, limit, work):
    forbidden, indexed = banned
    forced = {side for side, tag in positive if not tag}
    work.take(1 + len(positive))
    if forced & forbidden:
        return False
    for side in sorted(forced):
        for cut in required:
            work.take()
            if conflict(side, cut):
                return False
    blocked, clauses = set(), set()
    for side, tag in sorted(positive):
        if not tag:
            continue
        points = indexed.get(side, ())
        work.take(1 + len(points))
        blocked.update(point if tag == 1 else variable ^ point for point in points)
        for cut in required:
            work.take()
            possible = _compatible_options(cut, side, tag, variable)
            if not possible:
                return False
            if (0, 0) not in possible:
                clauses.add(tuple(sorted(set(possible))))
    return _has_assignment(tuple(sorted(clauses, key=lambda row: (len(row), row))), blocked, variable, limit, work)


def symbolic_connector(state, budget, work, *, required=None, forbidden=None, scopes=None, limits=None):
    """Test a checked inclusive projection interval over inherited named scopes.

    Each supplied scope adds required or forbidden cuts to the checked state.
    The caller proves that the interval holds in all supplied scopes and that
    their union covers any intended global case. A surviving arrangement is
    a necessary condition only. Forbidden zero refinements are relaxed.
    """
    limits = dict(LIMITS) if limits is None else LIMITS | limits
    if limits.keys() != LIMITS.keys() or any(type(value) is not int or value < 0 for value in limits.values()):
        raise ValueError('invalid symbolic connector allowance')
    reference = state['reference_bit']
    named = reference - 1
    universe = state['universe']
    if type(reference) is not int or reference < 2 or reference & named or universe != 2 * reference - 1:
        raise ValueError('invalid named reference rank')
    sites = tuple(budget.sites)
    if (not 1 <= len(sites) <= 32 or len(sites) != len(set(sites)) or
            any(type(site) is not int or site not in state['columns'] for site in sites) or
            any(type(value) is not int or value < 0 for value in (budget.intrinsic, budget.lower, budget.maximum)) or
            budget.lower < budget.intrinsic):
        raise ValueError('invalid checked projection budget')

    start = work.left
    result = dict(status='work_cap', complete=False, excluded=False, scopes=[], catalogue=[], families=[],
                  target=state.get('proof_target', state.get('target')),
                  sites=sites, intrinsic=budget.intrinsic, lower=budget.lower, maximum=budget.maximum)
    metrics = Counter()
    retained = {}
    closed = {}
    scope_inputs = {}
    base_required = frozenset(state['required']) | frozenset(() if required is None else required)
    base_forbidden = frozenset(state['forbidden']) | frozenset(() if forbidden is None else forbidden)
    requests = (('scope', (), ()),) if scopes is None else scopes
    stop = None

    def inspect():
        for label, add, omit in requests:
            work.take()
            if len(retained) + len(closed) == limits['scopes']:
                raise _Cap('scope_cap')
            if type(label) not in (int, str) or label in retained or label in closed:
                raise ValueError('invalid or duplicate scope label')
            must, ban, contradictory = _named_scope(named, base_required | frozenset(add),
                                                     base_forbidden | frozenset(omit), work)
            scope_inputs[label] = dict(required=sorted(must), forbidden=sorted(ban))
            if contradictory:
                closed[label] = dict(status='inconsistent_scope', excluded=True, complete=True)
            else:
                retained[label] = tuple(sorted(must)), ban
        if not retained:
            return
        projected = projection(state['columns'], sites, universe, work)
        floor = len(projected) - 1
        result.update(observed=len(projected), distinct_floor=floor)
        if not _connected(projected, len(sites), work):
            raise _Cap('disconnected_observations')
        if budget.intrinsic > floor:
            raise ValueError('supplied intrinsic floor exceeds connected observed genotype score')
        lower = max(budget.lower, floor)
        if lower > budget.maximum:
            return
        if budget.maximum > floor + 1:
            raise _Cap('score_range_cap')
        catalogues = iter_connector_realizations(projected, len(sites), universe, floor, budget.maximum, work,
                                                vertex_limit=limits['catalog_vertices'],
                                                network_limit=limits['numeric_families'],
                                                prefix_limit=limits['prefixes'], minimum_score=True,
                                                normalize_floor=True, expand_placements=False, repeat_limit=1)
        for inventory in catalogues:
            row = dict(score=inventory.score, complete=inventory.complete, status=inventory.reason,
                       families=len(inventory.families), work=inventory.work,
                       selected=inventory.score >= lower)
            result['catalogue'].append(row)
            if not row['selected']:
                continue
            if not inventory.complete:
                raise _Cap(inventory.reason)
            for ordinal, family in enumerate(inventory.families):
                groups, root, clone = _attachments(family, work)
                variable = clone[1] if clone is not None else 0
                stats = Counter()
                result['families'].append(dict(score=inventory.score, family=ordinal,
                                               variable_names=variable.bit_count(), counters=stats))
                common_required = tuple(sorted(set.intersection(*(set(must) for must, _ in retained.values()))))
                common_forbidden = set.intersection(*(set(ban) for _, ban in retained.values()))
                common_index = _ban_index(common_forbidden, variable, work)
                bans = {label: _ban_index(ban, variable, work) for label, (_, ban) in retained.items()}
                seen = set()
                for edges in _factor_trees(family, root, work, limits, metrics, stats):
                    positive = _oriented_sides(groups, root, clone, edges, work)
                    if positive in seen:
                        stats['duplicate_shape'] += 1
                        continue
                    if limits['cache_rows']:
                        if len(seen) == limits['cache_rows']:
                            seen.clear()
                            stats['cache_resets'] += 1
                        seen.add(positive)
                    if not _survives(common_required, common_index, positive, variable, limits['dpll_states'], work):
                        stats['shared_scope_veto'] += 1
                        continue
                    for label, (must, _) in list(retained.items()):
                        stats['scoped_checks'] += 1
                        if _survives(must, bans[label], positive, variable, limits['dpll_states'], work):
                            closed[label] = dict(status='relaxed_survivor', excluded=False, complete=True,
                                                 family=ordinal, family_score=inventory.score)
                            del retained[label]
                    if not retained:
                        return

    try:
        inspect()
    except ReplayLimit:
        stop = 'work_cap'
    except _Cap as error:
        stop = str(error)

    for label in retained:
        closed[label] = dict(status=stop or 'excluded', excluded=stop is None, complete=stop is None)
    if not closed and stop is None:
        raise ValueError('empty supplied scope union')
    result['scopes'] = [dict(label=label, **scope_inputs[label], **row) for label, row in closed.items()]
    result['work'] = start - work.left
    result['metrics'] = dict(metrics)
    result['complete'] = stop is None
    result['excluded'] = stop is None and all(row['excluded'] for row in closed.values())
    result['status'] = stop or ('excluded' if result['excluded'] else 'relaxed_survivor')
    return result
