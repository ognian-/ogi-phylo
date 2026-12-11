"""Check residual cutoff bounds against every assignment of small integer models."""

from fractions import Fraction
from itertools import combinations, product
from random import Random

from cutoff_residual_caps import capped_residual_flow, recover_cuts, replay_caps, rounds
from integer_surplus import Flow, validate
from laminar_cutoff_continue import TermCharge
from replay import Work


def exhaustive_ranges():
    random = Random(23)
    excluded = checked = empty = 0
    for attempt in range(260):
        count = 2 + attempt % 3
        budget = 1 + attempt % 6
        base = [1] * count
        lows = [random.randrange(3) for _ in base]
        ranks = tuple((i, j, random.randrange(1, 4)) for i, j in combinations(range(count), 2)
                      if random.randrange(2))
        clauses = tuple(tuple((i, random.randrange(1, 4))
                              for i in sorted(random.sample(range(count), random.randrange(1, 3))))
                        for _ in range(random.randrange(5)))
        model = dict(floors=base, ranks=ranks, clauses=clauses)
        terms = tuple(TermCharge(str(i), ((i + 1, Fraction(1)),),
                                 Fraction(1), Fraction(1), Fraction(1 + low))
                      for i, low in enumerate(lows))
        state = dict(model=dict(terms=terms, residue=0, ranks=ranks, clauses=clauses))
        proof = replay_caps(state, sum(base) + budget, Work(80_000), 80_000, probe_limit=40)
        feasible = [row for row in product(*(range(low, budget + 1) for low in lows))
                    if sum(row) <= budget and validate(model, row)]
        empty += not feasible
        if proof['status'].startswith('excluded'):
            assert not feasible, (proof, feasible)
            excluded += 1
        else:
            assert proof['status'] == 'open', proof
            for row in feasible:
                for i, value in enumerate(row):
                    block = proof['blocks'][i]
                    assert block['minimum'] <= base[i] + value <= block['maximum'], (proof, row)
                    checked += 1
    assert (excluded, empty, checked) == (165, 165, 1711)
    return attempt + 1, excluded, checked


def capacity_paths():
    flow = Flow(4)
    for end in (1, 2):
        flow.add(0, end, 1)
        flow.add(end, 3, 1)
    original = list(flow.capacity)
    witness = capped_residual_flow(flow, (0,), {3}, 1, Work(100))
    assert witness == [(1, (0, 2)), (1, (4, 6))]
    assert capped_residual_flow(flow, (0,), {3}, 2, Work(100)) is None
    assert flow.capacity == original


def scoped_caps():
    term = TermCharge('block:0', ((1, Fraction(1)),), Fraction(1), Fraction(1), Fraction(1))
    state = dict(model=dict(terms=(term,), residue=0, ranks=(), clauses=()),
                 columns={1: (0b0011, 0b11100)}, reference_bit=0b10000,
                 required=frozenset(), forbidden=frozenset())
    _, result = rounds(state, 1, Work(0), 80_000, 1)
    assert result == [dict(status='work_cap', scope=dict(required=[], forbidden=[]))]
    proof = replay_caps(state, 1, Work(100), 80_000)
    required, forbidden, facts = recover_cuts(state, proof['blocks'], Work(100))
    assert required == {0b0011} and not forbidden
    assert facts == [dict(block=0, site=1, cut='0x3', required=True, cap=1)]
    try:
        replay_caps(dict(model=dict(terms=(term, term), residue=0, ranks=(), clauses=())),
                    2, Work(100), 80_000)
    except ValueError:
        pass
    else:
        raise AssertionError('Conflicting original owner claims entered the doubled model')


if __name__ == '__main__':
    models, excluded, checked = exhaustive_ranges()
    capacity_paths()
    scoped_caps()
    print(models, 'integer models', excluded, 'verified exclusions', checked, 'feasible-coordinate bounds')
