"""Write the compact d10 price certificate from the original observations.

Only distinct binary word patterns (no names, sequences or multiplicities),
the allocation model and positive proof terms enter the packet. Its verifier
uses no optimizer, solution transcript or reported price minimum.
"""
from pathlib import Path
import sys
from optimal import check
from a19_repack_rows import Bank, parse_terms
from a38_sites import alignment, rows


def flat(pairs):
    return [v for pair in pairs for v in pair]


def write(data, scores):
    bank = Bank(data)
    n, _, physical = alignment(data, scores, 'd10')
    words = sorted(set(zip(*physical.values(), strict=True)))
    check((n, len(physical), len(words), bank.base, len(bank.rows), len(bank.copies))
          == (297, 148, 183, 375, 6007, 180), 'wrong d10 model')
    print('d10-quartets', 1)
    print('copies', *flat(sorted(bank.copies.items())))
    for j, mask in zip(physical, zip(*words, strict=True), strict=True):
        print('column', j, bank.owner[j], ''.join(mask))
    for row, rhs in bank.rows:
        print('row', rhs, len(row), *flat(sorted(row)))

    estimates = rows(Path(__file__).with_name('a38_allocations.tsv'))
    witnesses = [parse_terms(x['excess']) for x in estimates
                 if x['type'] == 'separated' and x['score'] == '628']
    check(len(witnesses) == 2, 'missing witness')
    for allocation in witnesses:
        print('witness', len(allocation), *flat(allocation.items()))

    def read(name):
        return rows(scores / f's38-{name}.tsv')

    # Use one exclusion per failed condition. The other arms are controls.
    arms = {r['fixed']: 'base' for r in read('sites-packing') if r['excluded'] == '1'}
    check(len(arms) == 41, 'wrong initial screen')
    for r in read('sites-conditional'):
        if r['excluded'] == '1' and r['arm'] in ('integer', 'pairs'):
            check(r['fixed'] not in arms, 'duplicate exclusion')
            arms[r['fixed']] = r['arm']
    extra = {(r['fixed'], r['arm'], int(r['index'])): r
             for r in read('sites-condition-prices') if r['arm'] in ('integer', 'pairs')}
    proofs = {(r['fixed'], r.get('arm', 'base')): parse_terms(r['dual'])
              for name in ('base', 'conditioning') for r in read('midpoint-' + name)}
    check(len(arms) == 106, 'wrong number of exclusions')
    for key, arm in sorted(arms.items()):
        paid = proofs[key, arm]
        original = [(i, u) for i, u in paid.items() if i < len(bank.rows)]
        lifts = [(i, u) for i, u in paid.items() if i >= len(bank.rows)]
        print('exclude', *flat(parse_terms(key).items()), len(original), len(lifts))
        print('packing', *flat(original))
        for i, u in lifts:
            r = extra[key, arm, i]
            check(int(r['multiplier']) == u, 'wrong price multiplier')
            print('price', *r['sites'].split(','), *r['weights'].split(','), u)
    print('end')


if __name__ == '__main__':
    data = Path(sys.argv[1]).resolve()
    scores = (Path(sys.argv[2]) if len(sys.argv) > 2
              else data / 'larch3-A38-B38.XgXx0aFq/scores')
    write(data, scores)
