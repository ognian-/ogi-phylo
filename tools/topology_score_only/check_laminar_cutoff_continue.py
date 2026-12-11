"""Check shared weighted slack, cutoff coverage, and the score-only continuation."""

from fractions import Fraction

from forced_block_bounds import Work
from laminar_cutoff_continue import (LIMITS, ChargeLedger, ProjectionBudget, TermCharge, allowances,
                                    disjoint_excludes, experiment, tighten_cap)


def charge(label, sites, coefficient, floor, scoped=None):
    coefficient = Fraction(coefficient)
    return TermCharge(label, tuple((site, Fraction(1)) for site in sites), coefficient,
                      coefficient * floor, coefficient * (scoped if scoped is not None else floor))


def shared_slack():
    groups = (charge('third', (1, 2), Fraction(1, 3), 70), charge('whole', (3, 4), 1, 11))
    ledger = ChargeLedger('floor', Fraction(602) - groups[0].intrinsic - groups[1].intrinsic, groups)
    total, rows = allowances((ledger,), 603, {})
    assert total['floor'] == 602
    assert [(row.lower, row.maximum) for row in rows] == [(70, 73), (11, 12)]
    total, rows = allowances((ledger,), 603, {(3, 4): 12})
    assert total['floor'] == 603
    assert [(row.lower, row.maximum) for row in rows] == [(70, 70), (12, 12)]

    competing = ChargeLedger('second', Fraction(542), (charge('overlap', (1, 2), Fraction(2, 3), 90),))
    totals, rows = allowances((ledger, competing), 603, {})
    assert totals == {'floor': 602, 'second': 602}
    assert rows[0].lower == 90 and rows[0].maximum == 73


def disjoint_caps():
    terms = (charge('left', (1, 2), 1, 2), charge('right', (3, 4), 1, 2))
    model = dict(terms=terms, residue=0, ranks=((0, 1, 2),), clauses=(((0, 1),),))
    limit = Work(10_000)
    assert disjoint_excludes(model, {}, 5, limit)
    assert not disjoint_excludes(model, {}, 6, limit)
    right = ProjectionBudget((3, 4), 2, 2, 4, ('right',))
    ceiling, evidence = tighten_cap(model, 1, right, {}, 6, limit)
    assert ceiling == 3
    assert [(row['score'], row['status']) for row in evidence] == [(3, 'allocation'), (4, 'excluded')]


def triplet():
    x, y, z = (0b011, 0b101, 0b110)
    blocks = ((x, y), (y, z), (x, z))
    columns = {i: (part, 0b1111 ^ part) for i, part in enumerate(sum(blocks, ()), start=1)}
    terms = tuple(charge(f'block:{i}', (2*i+1, 2*i+2), 1, 3) for i in range(len(blocks)))
    state = dict(columns=columns, reference_bit=8, universe=15, required=frozenset(), forbidden=frozenset(),
                 lower=9, upper=10, excluded=False, ledgers=(ChargeLedger('disjoint', Fraction(), terms),),
                 caps={}, model=None, evidence={})
    closed = experiment(state, 9, LIMITS, next_score=True)
    assert closed['decision'] == 'excluded' and closed['lower'] == closed['upper'] == 10
    assert len(closed['chart']['projected_groups']) == 3
    assert closed['chart']['cases']['connector_product']['excluded']
    assert closed['chart']['cases']['scaffold_attainment']['attained']

    # Each projection grants one extra unit at ten. An intersection of its
    # exact-floor prefixes is empty, while the actual original score exists.
    partial = experiment(state, 10, dict(LIMITS, score_slack=0))
    witness = partial['chart']['cases']['connector_witness']
    assert partial['decision'] == 'attained' and partial['lower'] == 9 and partial['upper'] == 10
    assert not partial['chart']['projected_groups']
    assert witness['status'] == 'witness_open' and witness['search_status'] == 'excluded'
    assert not witness['excluded'] and not witness['complete']

    capped = experiment(state, 9, dict(LIMITS, connector_work=0, chart_work=0))
    assert capped['decision'] == 'open' and capped['lower'] == 9
    assert capped['chart']['status'] == 'work_cap'


if __name__ == '__main__':
    shared_slack()
    disjoint_caps()
    triplet()
    print('weighted slack, three-family exact exclusion, score attainment and capped-open controls passed')
