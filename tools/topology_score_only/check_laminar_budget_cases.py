"""Check exact score branches, shared slack and safe continuation limits."""

from dataclasses import asdict
from fractions import Fraction
import json

from forced_block_bounds import Work
from laminar_budget_cases import branch_projection, score_budget
from laminar_cutoff_continue import ChargeLedger, TermCharge


PIVOT, OTHER, TAIL = (1, 2), (3, 4), (5, 6)


def term(name, sites, weight, intrinsic):
    weight = Fraction(weight)
    return TermCharge(name, tuple((site, Fraction(1)) for site in sites), weight,
                      weight * intrinsic, weight * intrinsic)


def problem(target, ledgers, model=None, caps=None):
    columns = {site: (0b011, 0b1100) for site in range(1, 7)}
    return dict(columns=columns, required=frozenset(), forbidden=frozenset(), reference_bit=8,
                ledgers=ledgers, model=model, caps=caps or {}, lower=0, excluded=False, proof_target=target)


def budget(result, sites):
    return next(row for row in result.budgets if row.sites == sites)


def shared_capacity():
    weighted = ChargeLedger('weighted', Fraction(10, 3), (term('pivot', PIVOT, 1, 2),
                                                          term('other', OTHER, Fraction(1, 3), 2)))
    overlap = ChargeLedger('overlap', Fraction(9, 2), (term('joined', (1, 2, 3), Fraction(1, 2), 3),))
    state = problem(7, (weighted, overlap))
    seen = branch_projection(state, 7, PIVOT, Work(10_000))
    assert (seen.lower, seen.maximum, seen.complete, seen.excluded) == (2, 3, True, False)
    left, right = seen.children
    assert left.equalities == ((PIVOT, 2),) and right.equalities == ((PIVOT, 3),)
    assert (budget(right, PIVOT).lower, budget(right, PIVOT).maximum) == (3, 3)
    assert left.totals == {'weighted': '6', 'overlap': '6'}
    assert right.totals == {'weighted': '7', 'overlap': '7'}
    # Disjoint complement allowance additionally caps the other group at
    # three even though its weight-one-third ledger allows five.
    assert budget(left, OTHER).maximum == 3 and budget(right, OTHER).maximum == 2
    assert budget(right, (1, 2, 3)).lower == 4
    assert budget(left, (5,)).maximum == 2 and budget(right, (5,)).maximum == 1
    assert json.dumps(asdict(seen)) == json.dumps(asdict(branch_projection(state, 7, PIVOT, Work(10_000))))

    residual = score_budget(state, 7, Work(10_000), equalities=((PIVOT, 3),), complement_floor=(PIVOT, 5))
    assert residual.excluded and residual.reason == 'complement_floor'
    assert residual.complement == dict(sites=PIVOT, floor=5, remaining=4)
    short = branch_projection(state, 7, PIVOT, Work(10_000), case_limit=1)
    assert not short.complete and not short.children and not short.excluded
    capped = branch_projection(state, 7, PIVOT, Work(0))
    assert not capped.complete and not capped.excluded and capped.parent.reason == 'work_cap'


def fixed_integer_variables():
    terms = (term('p', PIVOT, 1, 2), term('o', OTHER, 1, 2), term('t', TAIL, 1, 2))
    model = dict(terms=terms, residue=0, ranks=((0, 1, 2),), clauses=())
    state = problem(8, (ChargeLedger('disjoint', Fraction(), terms),), model, {OTHER: 2})
    # Paying at least three would allow the model to raise the pivot to
    # four. The exact branch at three keeps that variable fixed.
    loose = score_budget(state, 8, Work(10_000), minima={PIVOT: 3})
    assert loose.model['status'] == 'allocation' and loose.model['allocation'][0] == 4
    exact = branch_projection(state, 8, PIVOT, Work(10_000))
    assert exact.complete and [child.excluded for child in exact.children] == [True, True, False]
    assert all(child.reason == 'integer_model' for child in exact.children[:2])
    assert exact.children[-1].model['allocation'] == (4, 2, 2)

    for data, equalities in ((state | {'proof_target': 7}, ()), (state, (((1, 1), 2),)),
                             (state, (((1, 7), 2),)), (state, ((PIVOT, 2), (PIVOT, 3)))):
        try:
            score_budget(data, 8, Work(10_000), equalities=equalities)
        except ValueError:
            continue
        raise AssertionError('malformed or out-of-cutoff condition was accepted')


if __name__ == '__main__':
    shared_capacity()
    fixed_integer_variables()
    print('shared rational slack, overlap repricing, fixed integer branches, replay and caps passed')
