"""Check compiled arrangement coverage and branching on small complete inputs."""

from fractions import Fraction

from check_refinement import binary_trees, displayed, site_cost
from forced_block_bounds import Work
from laminar_arrangements import arrangement_cover, reprice_arrangements, study_arrangements
from laminar_budget_cases import score_budget
from laminar_cutoff_continue import ChargeLedger, TermCharge


REFERENCE = 16
NAMED = REFERENCE - 1
UNIVERSE = (REFERENCE << 1) - 1


def problem(cuts, groups, target):
    columns = {index + 1: (mask, UNIVERSE ^ mask) for index, mask in enumerate(cuts)}
    terms = tuple(TermCharge(f'block:{i}', tuple((site, Fraction(1)) for site in group),
                             Fraction(1), Fraction(len(group)), Fraction(len(group)))
                  for i, group in enumerate(groups))
    assert sorted(site for group in groups for site in group) == sorted(columns)
    return dict(columns=columns, reference_bit=REFERENCE, universe=UNIVERSE,
                required=frozenset(), forbidden=frozenset(), proof_target=target,
                lower=sum(map(len, groups)), caps={}, model=None, excluded=False,
                ledgers=(ChargeLedger('disjoint', Fraction(), terms),))


def fits(case, tree):
    cuts = displayed(tree)
    return cuts.issuperset(case['required']) and not cuts.intersection(case['forbidden'])


def score(tree, masks):
    return sum(site_cost(tree, [(cut >> tip) & 1 for tip in range(4)], 0) for cut in masks)


def empty_join():
    masks = (3, 3, 5, 5)
    state = problem(masks, ((1, 2), (3, 4)), 4)
    budget = score_budget(state, 4, Work(10_000))
    assert not budget.excluded
    result = study_arrangements(state, 4, iter(budget.budgets), Work(100_000))
    assert result['status'] == 'empty_arrangement_join' and result['excluded']
    assert result['cover']['complete_groups'] == 2
    assert result['cover']['stages'][-1]['crossings'] == 1
    assert min(score(tree, masks) for tree in binary_trees(NAMED)) == 6


def reprice_cover():
    masks = (3, 3, 5)
    state = problem(masks, ((1, 2), (3,)), 3)
    budget = score_budget(state, 3, Work(10_000))
    assert not budget.excluded
    cover = arrangement_cover(state, budget.budgets, Work(100_000))
    assert cover['complete'] and cover['tried'] and not cover['excluded']
    assert cover['cases'] == [dict(required=[3], forbidden=[])]
    trees = list(binary_trees(NAMED))
    eligible = [tree for tree in trees if score(tree, masks[:2]) == 2]
    assert eligible and all(fits(cover['cases'][0], tree) for tree in eligible)
    assert all(fits(cover['cases'][0], tree) == (tree in eligible) for tree in trees)
    priced = reprice_arrangements(state, 3, budget.budgets, cover, Work(100_000))
    assert priced['complete'] and priced['excluded'] and priced['cases'][0]['status'] == 'ledger_floor'
    assert min(score(tree, masks) for tree in trees) == 4

    for limits, status in ((dict(group_work=0), 'no_complete_group'),
                           (dict(case_cap=0), 'normalization_case_cap')):
        capped = arrangement_cover(state, budget.budgets, Work(100_000), limits=limits)
        assert capped['status'] == status and not capped['excluded']
        assert capped['cases'] == ([dict(required=[], forbidden=[])] if capped['complete'] else [])
    priced = reprice_arrangements(state, 3, budget.budgets, cover, Work(0))
    assert not priced['complete'] and not priced['tried'] and not priced['excluded']
    try:
        reprice_arrangements(state, 4, budget.budgets, cover, Work(100_000))
    except ValueError as stop:
        assert 'different TOTAL cutoff' in str(stop)
    else:
        raise AssertionError('foreign cutoff received a price')


if __name__ == '__main__':
    empty_join()
    reprice_cover()
    print('complete arrangements, crossing exclusion, scoped pricing and budget guards passed')
