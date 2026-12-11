"""Exhaustive integer projection-score cases for an independently checked cutoff."""

from collections import defaultdict
from dataclasses import dataclass
from fractions import Fraction

from forced_block_bounds import ReplayLimit
from integer_surplus import Search, caps, check_model, validate
from laminar_cutoff_continue import ProjectionBudget, ceil
from split_proof import conflict


@dataclass(frozen=True)
class BudgetResult:
    target: int
    equalities: tuple
    minima: tuple
    budgets: tuple
    totals: dict
    residual: dict
    complement: dict | None
    model: dict
    excluded: bool
    reason: str
    work: int


@dataclass(frozen=True)
class BudgetBranch:
    target: int
    sites: tuple
    lower: int | None
    maximum: int | None
    complete: bool
    parent: BudgetResult
    probes: tuple
    children: tuple

    @property
    def excluded(self):
        return self.complete and (self.parent.excluded or all(case.excluded for case in self.children))


def coordinates(state, sites):
    sites = tuple(sites)
    if (not sites or any(type(site) is not int or site not in state['columns'] for site in sites)
            or len(set(sites)) != len(sites)):
        raise ValueError('budget case uses duplicate or foreign original columns')
    return tuple(sorted(sites))


def singleton_floors(state, work):
    floors = {}
    required, forbidden = state['required'], state['forbidden']
    for site, groups in state['columns'].items():
        work.take(1 + len(groups))
        lower = len(groups) - 1
        if lower == 1:
            cut = next(group for group in groups if not group & state['reference_bit'])
            if cut in forbidden:
                lower = 2
            else:
                work.take(len(required))
                if any(conflict(cut, other) for other in required):
                    lower = 2
        floors[site] = lower
    return floors


def charge(weights, singleton, minimums, work):
    """Use at most one overlapping minimum in a linear charge."""
    work.take(len(weights))
    base = sum(weight * singleton[site] for site, weight in weights.items())
    result = base
    for sites, lower in minimums.items():
        work.take(len(sites))
        weight = min(weights.get(site, 0) for site in sites)
        if weight:
            extra = max(0, lower - sum(singleton[site] for site in sites))
            result = max(result, base + weight * extra)
    return result


def interval_budgets(state, target, singleton, minimums, exact, complement_floor, work):
    groups = defaultdict(list)
    totals = {}
    for ledger in state['ledgers']:
        load = defaultdict(Fraction)
        rows = []
        if ledger.name in totals:
            raise ValueError('duplicate checked charge ledger')
        for term in ledger.terms:
            work.take(len(term.support) + 1)
            coefficients = dict(term.support)
            if (not coefficients or len(coefficients) != len(term.support) or term.factor <= 0
                    or any(site not in singleton or slope <= 0 for site, slope in coefficients.items())):
                raise ValueError('invalid checked original-coordinate charge')
            weights = {site: term.factor * slope for site, slope in coefficients.items()}
            for site, weight in weights.items():
                load[site] += weight
                if load[site] > 1:
                    raise ValueError('checked charge ledger exceeds a column capacity')
            rows.append((term, max(term.scoped_charge(minimums), charge(weights, singleton, minimums, work))))
        work.take(len(singleton))
        residue_weights = {site: 1 - load[site] for site in singleton if load[site] < 1}
        residue = max(ledger.residue, charge(residue_weights, singleton, minimums, work))
        paid_terms = sum(paid for _, paid in rows)
        total = totals[ledger.name] = residue + paid_terms
        for term, paid in rows:
            if (unit := term.uniform) is not None:
                groups[term.sites].append((term.original, ceil(paid / unit),
                                           (paid + target - total) // unit, term.label))
        # A scalar residual floor may include stronger prices for individual
        # columns. Rebuild the other residual sites from known pointwise
        # floors before deriving a ceiling on any one of them.
        work.take(len(residue_weights))
        residue_base = sum(weight * singleton[site] for site, weight in residue_weights.items())
        balance = target - paid_terms - residue_base
        for site, weight in residue_weights.items():
            original = len(state['columns'][site]) - 1
            groups[(site,)].append((original, singleton[site], singleton[site] + balance // weight,
                                    f'{ledger.name}:residual'))
    for sites, minimum in minimums.items():
        original = sum(len(state['columns'][site]) - 1 for site in sites)
        groups[sites].append((original, max(minimum, sum(singleton[site] for site in sites)),
                              target, 'scoped_minimum'))
    for sites, score in exact.items():
        groups[sites].append((0, score, score, 'exact_case'))

    work.take(len(singleton) + sum(map(len, exact)))
    singleton_total = sum(singleton.values())
    pivot_rows = [(set(pivot), score, sum(singleton[site] for site in pivot)) for pivot, score in exact.items()]
    budgets = []
    for sites, rows in groups.items():
        work.take(1 + len(sites) * (1 + len(exact)))
        domain = set(sites)
        domain_floor = sum(singleton[site] for site in sites)
        intrinsic = max(row[0] for row in rows)
        lower = max(row[1] for row in rows)
        maximum = min(min(row[2] for row in rows), state['caps'].get(sites, target))
        for retained, score, retained_floor in pivot_rows:
            if domain <= retained:
                maximum = min(maximum, score - (retained_floor - domain_floor))
            elif domain.isdisjoint(retained):
                maximum = min(maximum, target - score - (singleton_total - retained_floor - domain_floor))
        if complement_floor and complement_floor[0] == sites:
            maximum = min(maximum, target - complement_floor[1])
        budgets.append(ProjectionBudget(sites, intrinsic, lower, maximum, tuple(row[3] for row in rows)))
    return totals, tuple(budgets)


def model_case(model, budgets, target, work):
    if not model:
        return dict(status='unavailable')
    terms = model['terms']
    work.take(1 + len(terms) + len(model['ranks']) + len(model['clauses']))
    by_sites = {budget.sites: budget for budget in budgets}
    originals = [term.original for term in terms]
    floors = [max(group.lower, original) if (group := by_sites.get(term.sites)) else original
              for term, original in zip(terms, originals, strict=True)]
    paid = [lower - original for lower, original in zip(floors, originals, strict=True)]
    remaining = target - int(model['residue']) - sum(floors)
    if remaining < 0:
        return dict(status='excluded', remaining=remaining, nodes=0)
    ranks = tuple((a, b, effective) for a, b, rank in model['ranks']
                  if (effective := rank - paid[a] - paid[b]) > 0)
    clauses = []
    for clause in model['clauses']:
        shifted = tuple((index, threshold - paid[index]) for index, threshold in clause)
        if all(amount > 0 for _, amount in shifted):
            clauses.append(shifted)
    transformed = dict(floors=floors, ranks=ranks, clauses=clauses)
    check_model(transformed)
    high = caps(transformed)
    for i, term in enumerate(terms):
        if (group := by_sites.get(term.sites)) is not None:
            high[i] = min(high[i], group.maximum - floors[i])
    graph_work = (1 + len(terms) + sum(rank for _, _, rank in ranks)
                  + sum(threshold for clause in clauses for _, threshold in clause))
    node_cap = min(2048, work.left // graph_work)
    if not node_cap:
        return dict(status='work_cap', remaining=remaining, nodes=0)

    class MeteredSearch(Search):
        def step(self, low, high, depth=0):
            work.take(graph_work)
            return super().step(low, high, depth)

    solver = MeteredSearch(transformed, remaining, node_cap, 1200)
    try:
        allocation = solver.step([0] * len(terms), high)
    except ReplayLimit:
        return dict(status='work_cap', remaining=remaining, nodes=solver.stats['nodes'])
    result = dict(status='work_cap' if solver.open else 'excluded', remaining=remaining,
                  nodes=solver.stats['nodes'], trace=solver.digest.hexdigest())
    if allocation is not None:
        if (not validate(transformed, allocation) or sum(allocation) > remaining
                or any(amount > maximum for amount, maximum in zip(allocation, high, strict=True))):
            raise ValueError('conditional integer allocation left its checked case')
        result['status'] = 'allocation'
        result['allocation'] = tuple(a + b for a, b in zip(allocation, floors, strict=True))
    return result


def score_budget(state, target, work, *, equalities=(), minima=None, complement_floor=None):
    """Reprice a branch in the state's replayed scope, with exact paid scores.

    Additional minima are already checked at this scope. The optional
    complement lower covers every original coordinate outside its pivot.
    An allocation only witnesses the relaxation. It cannot certify a tree.
    """
    if type(target) is not int or target < 0 or state.get('proof_target') != target:
        raise ValueError('budget conditions must use their exact replayed cutoff')
    minimums, exact = {}, {}
    for rows, output in (((minima or {}).items(), minimums), (equalities, exact)):
        for sites, value in rows:
            sites = coordinates(state, sites)
            if type(value) is not int or value < 0 or sites in output:
                raise ValueError('invalid or duplicate projected score condition')
            output[sites] = value
    if complement_floor:
        pivot, floor = complement_floor
        if type(floor) is not int or floor < 0:
            raise ValueError('invalid checked complement floor')
        complement_floor = coordinates(state, pivot), floor
    all_minima = minimums | {sites: max(score, minimums.get(sites, 0)) for sites, score in exact.items()}
    start = work.left
    totals, budgets, complement = {}, (), None
    model = dict(status='unavailable')
    excluded, reason = False, 'open'
    try:
        singleton = singleton_floors(state, work)
        totals, budgets = interval_budgets(state, target, singleton, all_minima, exact, complement_floor, work)
        if complement_floor and complement_floor[0] in exact:
            pivot, floor = complement_floor
            complement = dict(sites=pivot, floor=floor, remaining=target - exact[pivot])
        if state['excluded'] or state['lower'] > target:
            excluded, reason = True, 'parent_excluded'
        elif complement and complement['floor'] > complement['remaining']:
            excluded, reason = True, 'complement_floor'
        elif any(value > target for value in totals.values()):
            excluded, reason = True, 'ledger_floor'
        elif any(budget.lower > budget.maximum for budget in budgets):
            excluded, reason = True, 'projection_interval'
        else:
            model = model_case(state['model'], budgets, target, work)
            if model['status'] == 'excluded':
                excluded, reason = True, 'integer_model'
    except ReplayLimit:
        reason = 'work_cap'
    return BudgetResult(target, tuple(sorted(exact.items())), tuple(sorted(minimums.items())), budgets,
                        {name: str(price) for name, price in totals.items()},
                        {name: str(target - price) for name, price in totals.items()},
                        complement, model, excluded, reason, start - work.left)


def branch_projection(state, target, sites, work, *, minima=None, complement_floor=None, case_limit=16):
    """Partition an inclusive score interval into replayable equalities."""
    if type(case_limit) is not int or case_limit < 0:
        raise ValueError('invalid projected score case allowance')
    sites = coordinates(state, sites)
    parent = score_budget(state, target, work, minima=minima, complement_floor=complement_floor)
    if parent.excluded or parent.reason == 'work_cap':
        return BudgetBranch(target, sites, None, None, parent.excluded, parent, (), ())
    pivot = next((row for row in parent.budgets if row.sites == sites), None)
    if pivot is None:
        raise ValueError('no checked projection in the requested score case')
    minima = dict(parent.minima)
    lower, maximum = pivot.lower, pivot.maximum
    probes = []
    # When a structural block's score ceiling is loose, prove a stronger
    # one by asking the checked model for a high-score allocation.
    low, high = lower, maximum
    if state['model'] and high - low + 1 > case_limit:
        while low < high:
            middle = (low + high + 1) // 2
            test = score_budget(state, target, work, minima=minima | {sites: middle},
                                complement_floor=complement_floor)
            probes.append((middle, test.excluded, test.reason, test.model['status'], test.work))
            if test.reason == 'work_cap' or test.model['status'] == 'work_cap':
                break
            if test.excluded:
                high = middle - 1
            else:
                low = middle
        maximum = high
    if maximum - lower + 1 > case_limit:
        return BudgetBranch(target, sites, lower, maximum, False, parent, tuple(probes), ())
    children = tuple(score_budget(state, target, work, equalities=((sites, score),), minima=minima,
                                  complement_floor=complement_floor) for score in range(lower, maximum + 1))
    return BudgetBranch(target, sites, lower, maximum, True, parent, tuple(probes), children)
