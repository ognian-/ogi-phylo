"""Check split implications, paired exclusion and refusal on a tiny basis."""

from fractions import Fraction

from cutoff_split_propagation import propagate, propagate_scope, scoped_price
from forced_block_bounds import Work
from laminar_cutoff_continue import ChargeLedger


FIRST, SECOND = 0b0011, 0b0110
REFERENCE, UNIVERSE = 0b10000, 0b11111


def binary_covers(names):
    if names.bit_count() == 1:
        return (frozenset(),)
    anchor = names & -names
    result = []
    left = (names - 1) & names
    while left:
        if left & anchor:
            right = names ^ left
            for a in binary_covers(left):
                for b in binary_covers(right):
                    result.append(a | b | {left, right})
        left = (left - 1) & names
    return tuple(result)


def toy(target):
    cuts = FIRST, FIRST, SECOND
    columns = {i: (cut, UNIVERSE ^ cut) for i, cut in enumerate(cuts, start=1)}
    topologies = binary_covers(REFERENCE - 1)

    def price(required, forbidden):
        # On this basis each binary column has two minority leaves. Its
        # minimum cost is one if the cut is displayed and two otherwise.
        scores = [sum(1 + (cut not in tree) for cut in cuts) for tree in topologies
                  if required <= tree and not tree & forbidden]
        floor = min(scores, default=7)
        return (ChargeLedger('weighted', Fraction(floor), ()),), 1

    return dict(columns=columns, required=frozenset(), forbidden=frozenset(), reference_bit=REFERENCE,
                universe=UNIVERSE, ledgers=(ChargeLedger('weighted', Fraction(3), ()),),
                model=None, caps={}, lower=3, upper=4, excluded=False, proof_target=target,
                reprice=price, evidence={'kind': 'constructed_control'})


def main():
    limits = dict(pairs=8, pricing_work=20, model_work=2000)
    narrowed = propagate(toy(4), 4, **limits)
    assert narrowed['final']['required'] == [hex(FIRST)] and not narrowed['excluded']
    first, = narrowed['records']
    assert first['forced'] == 'required' and first['absent']['excluded'] and not first['present']['excluded']
    ordered_state, ordered_budget, ordered = propagate_scope(toy(4), 4, **limits, order=(SECOND, FIRST))
    assert [row['split'] for row in ordered['records']] == [hex(SECOND), hex(FIRST)]
    assert ordered_state['required'] == {FIRST} and ordered_state['forbidden'] == {SECOND}
    assert ordered_budget is not None and not ordered_budget.excluded

    closed = propagate(toy(3), 3, **limits)
    assert closed['status'] == 'excluded' and closed['lower'] == 4
    assert all(closed['records'][0][arm]['excluded'] for arm in ('present', 'absent'))
    refused = propagate(toy(3), 3, **dict(limits, model_work=0))
    assert not refused['excluded'] and refused['lower'] == 3
    assert all(row[arm]['status'] == 'work_cap' for row in refused['records'] for arm in ('present', 'absent'))
    _, exact_budget, exact = propagate_scope(toy(4), 4, **limits, equalities=(((1,), 5),))
    assert exact['excluded'] and exact['equalities'] == [[[1], 5]]
    assert exact['lower'] == 3 and exact_budget is None

    retained = ChargeLedger('weighted', Fraction(4), ())
    state = dict(toy(3), ledgers=(retained,), reprice=lambda *_: ((ChargeLedger('weighted', Fraction(3), ()),), 1))
    priced, budget, row = scoped_price(state, 3, Work(2000))
    assert priced['ledgers'] == (retained,) and row['excluded'] and budget.excluded
    open_state = dict(toy(3), reprice=lambda *_: ((), 1))
    refused_price = propagate(open_state, 3, **limits)
    assert refused_price['status'] == 'pricing_work_cap' and not refused_price['excluded']
    print('cutoff split propagation checks passed')


if __name__ == '__main__':
    main()
