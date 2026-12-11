"""Exhaustive shared-slack coverage controls on small original-column domains."""

from fractions import Fraction

from check_refinement import binary_trees, displayed, site_cost
from laminar_cutoff_continue import ChargeLedger, TermCharge
from laminar_full_chart import scaffold_language, score_basis_from_columns, score_full_language
from laminar_shared_cover import derive_shared_cover, shared_cover_language
from replay import Work


def state_for(owned, cuts, ranks, clauses, target, required=(), forbidden=()):
    reference = 1 << 5
    universe = (reference << 1) - 1
    columns = {site: (cut, universe ^ cut) for site, cut in cuts.items()}
    terms = tuple(TermCharge(f'block:{i}', tuple((site, Fraction(1)) for site in group), Fraction(1),
                             Fraction(floor), Fraction(floor)) for i, (group, floor) in enumerate(owned))
    ledger = ChargeLedger('disjoint', Fraction(), terms)
    return dict(columns=columns, reference_bit=reference, universe=universe,
                required=frozenset(required), forbidden=frozenset(forbidden), proof_target=target,
                model=dict(terms=terms, ranks=ranks, clauses=clauses, residue=0), ledgers=(ledger,))


def score(tree, cuts):
    return sum(site_cost(tree, [(cut >> tip) & 1 for tip in range(5)], 0) for cut in cuts.values())


def positive_cover():
    cuts = {1: 3, 2: 3, 3: 7, 4: 24, 5: 5, 6: 6}
    # One invariant column in each of the last two blocks keeps them in the
    # outside portfolio. Their two informative cuts cross, giving a checked
    # rank of one across those disjoint blocks.
    owned = [((site,), 1) for site in range(1, 5)] + [((5, 7), 1), ((6, 8), 1)]
    state = state_for(owned, cuts, ((4, 5, 1),), (), 8)
    proof = derive_shared_cover(state, 8, Work(100_000))
    assert proof['complete'] and proof['outside_floor'] == 1 and proof['outside_exact'] and proof['slack'] == 1
    assert proof['selected_binary_slots'] == 4
    assert {row['omitted'] for row in proof['cases']} == {(), (7,), (24,)}

    def covers(tree, case):
        clades = displayed(tree)
        return clades.issuperset(case['required']) and not clades.intersection(case['forbidden'])

    named = state['reference_bit'] - 1
    candidates = binary_trees(named)
    eligible = [tree for tree in candidates if score(tree, cuts) <= 8]
    assert eligible and all(any(covers(tree, case) for case in proof['cases']) for tree in eligible)
    assert any(not any(covers(tree, case) for case in proof['cases']) for tree in candidates)
    partition = score_basis_from_columns(state['columns'], state['reference_bit'], Work(10_000))
    language = shared_cover_language(state, proof, Work(100_000))
    result = score_full_language(partition, language, 8, Work(500_000))
    assert result['attained'] and result['minimum'] == min(score(tree, cuts) for tree in eligible)
    print('shared debit retains every eligible topology and counts duplicate cuts by coordinate')
    return state, owned, cuts


def projected_cover(owned, cuts):
    state = state_for(owned, cuts, ((4, 5, 1),), (), 7)
    proof = derive_shared_cover(state, 7, Work(100_000), projected_floors=((5, 7),))
    assert proof['complete'] and proof['outside_floor'] == 0 and proof['slack'] == 1
    assert {row['relaxed_floors'] for row in proof['cases']} == {(), ((5, 7),)}
    named = state['reference_bit'] - 1
    grammar = scaffold_language(named, (cuts[5],), (), Work(1000))
    language = shared_cover_language(state, proof, Work(100_000), floor_languages={((5, 7), 1): grammar})
    partition = score_basis_from_columns(state['columns'], state['reference_bit'], Work(10_000))
    all_scores = [score(tree, cuts) for tree in binary_trees(named)]
    result = score_full_language(partition, language, 7, Work(500_000))
    assert result['complete'] and result['excluded'] == (min(all_scores) > 7)
    print('optional projected-floor condition composes in the same topology cover')


def guards(state, owned, cuts):
    for settings, status in ((dict(case_cap=0), 'case_cap'), (dict(case_cap=1), 'case_cap')):
        answer = derive_shared_cover(state, 8, Work(100_000), **settings)
        assert answer['status'] == status and not answer['complete'] and not answer['excluded'] and not answer['cases']
    answer = derive_shared_cover(state, 8, Work(0))
    assert answer['status'] == 'work_cap' and not answer['complete'] and not answer['excluded']
    weak = derive_shared_cover(state, 8, Work(100_000), model_work=0)
    assert weak['complete'] and weak['outside_floor'] == 0 and weak['slack'] == 2
    for problem, cutoff in (
            (state, 9),
            (state_for(owned + [((1,), 1)], cuts, ((4, 5, 1),), (), 8), 8),
            (dict(state, model=dict(state['model'], residue=1)), 8)):
        try:
            derive_shared_cover(problem, cutoff, Work(100_000))
        except ValueError:
            pass
        else:
            raise AssertionError('stale cutoff or invalid model ownership was accepted')
    negative = state_for(owned, cuts, ((4, 5, 1),), (), 4)
    answer = derive_shared_cover(negative, 4, Work(100_000))
    assert answer['complete'] and answer['excluded'] and answer['outside_floor'] == 0
    assert shared_cover_language(negative, answer, Work(100_000)).root is None


if __name__ == '__main__':
    state, owned, cuts = positive_cover()
    projected_cover(owned, cuts)
    guards(state, owned, cuts)
