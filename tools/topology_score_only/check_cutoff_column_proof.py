"""Small independent checks on scope and coordinate ownership in cutoff repricing."""

from check_near_cutoff_proof import make_block, matrix, scoped_minimum, score_table, states
from cutoff_column_proof import CutoffPricing, PalettePricing, scope_sets, split_cases
from forced_block_bounds import Work
from near_cutoff import Block, NearCutoff
from weighted_column_proof import search_weighted_columns


def run():
    fixture = matrix('overlapping-cutoff-credits', 4, (0x03, 0x05, 0x09))
    scores = score_table(fixture)
    rows = states(fixture)
    columns = {pos + 1: tuple(sum(1 << tip for tip, row in enumerate(rows) if row[pos] == state)
                              for state in sorted(set(column)))
               for pos, column in enumerate(zip(*rows, strict=True))}
    blocks = [make_block(fixture, coordinates, index, Block)
              for index, coordinates in enumerate(((0, 1), (2,)))]
    basis = NearCutoff(blocks, columns, fixture.full + 1, (0x03, 0x05, 0x09), min(scores.values()), {}, 4)
    receipt = search_weighted_columns(basis, basis, Work(1))
    first, = receipt['terms']
    assert first['sites'] == (1, 2) and first['lower'] == 3
    second = dict(first, sites=(1, 3), method='projection', anchor=-1, exact=True, coefficient='1/2')
    receipt['terms'] = [dict(first, coefficient='1/2'), second]
    pricing = CutoffPricing(basis, (receipt,), 100_000)
    required, absent = frozenset({0x09}), frozenset()
    capped = pricing.certify_group(0, required, absent, 0, 0)
    assert not capped['check']['complete'] and not pricing.scoped
    check = pricing.certify_group(0, required, absent, 100_000, 100_000)
    assert check['check']['excluded'] and check['check']['floor'] == 4

    price = pricing.price(required, absent, True, detail=True)
    slate, = price['weighted']
    assert slate['rational'] == '5'
    assert [row['inherited'] for row in slate['terms']] == [4, 3]
    assert [row['coefficient'] for row in slate['terms']] == ['1/2', '1/2']
    assert price['lower'] == scoped_minimum(scores, required, absent)

    outside = pricing.price(absent, absent, detail=True)['weighted'][0]
    assert [row['inherited'] for row in outside['terms']] == [3, 3]
    assert outside['rational'] == '4'

    fork = split_cases(pricing, 4, absent, absent, (1, 3))
    assert len(fork['cases']) == 4 and fork['conditional_lower'] <= min(scores.values())
    for arm in fork['cases']:
        minimum = scoped_minimum(scores, *scope_sets(arm['scope']))
        if minimum is not None:
            assert arm['price']['lower'] <= minimum

    capped_palette = PalettePricing(basis, 0)
    assert capped_palette.palette(required) is None and capped_palette.completed == 0
    assert capped_palette.capped == 1
    assert capped_palette.apply(required, absent, None) == {1: 2, 2: 2, 3: 1}
    print('weighted cutoff scope, fractional overlap, full branch cover and budget stops checked')


if __name__ == '__main__':
    run()
