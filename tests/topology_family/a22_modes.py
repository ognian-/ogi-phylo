"""One-way A22 d10 forecast seal with the frozen A21 hub and mode forecaster."""
import csv
from hashlib import sha256
from pathlib import Path
import sys

from a19_repack import check, pin, records, table
from a19_repack_branch import ledger
from a19_repack_rows import Bank, Conditions
from a20_crossprice import Atlas
from a20_separate import verify_primal
from a21_modes import BUDGET, FORMAT, METHODS, NULLS, Supports, digest, rank

PREVIOUS = 'larch3-A21-B21.zMYXFzug/proof'
PRIOR_HASH = '7b3d6506c2af50b8659715265b1255a4446c14980cddb304f453f0b4da3c9429'
PARENT_HASH = 'e05c3493349914a2d06c6377917eab03f8d3213f18e609047bde0dedf69c152b'
CHILD_METHODS = ('direct', 'modes', 'mix4', 'mix7', 'rand4')
METERS = 'live options tests misses sides pairs disjoint orientations offers svd cells dimension retained'
COLUMNS = 'parent i j k hub deficit capacity loss small large options neighbors spectral residual'


def lottery(parent, draw, ids):
    """Fixed pseudorandom order on the whole candidate list, then prefix."""
    def priority(row):
        return sha256(f'A22/{parent}/{draw}/{row}'.encode()).digest(), row
    return sorted(ids, key=priority)[:4]


def retain(first, later):
    return list(dict.fromkeys([*first,*later]))[:BUDGET]


def combine(early, later, parent):
    old = early['direct']
    current = later['direct']
    return {'direct':current, 'modes':later['modes'], 'mix4':retain(old[:4],current),
            'mix7':retain(old[:7],current), 'rand4':retain(lottery(parent,0,old),current)}


def append(target, address, name, ids):
    check(len(ids) <= BUDGET and len(set(ids))==len(ids), 'malformed purchase')
    if not ids:
        target.append([*address, name, 0, '-', '-', '-'])
    target.extend([*address, name, k, *triple] for k, triple in enumerate(ids, 1))


def random_menu(target, address, ids):
    for j in range(NULLS):
        append(target, address, 'draw'+str(j), lottery(address[0],j,ids))


def location(r):
    return int(r['box']),int(r['piece']),r['path']


def read_panel(data, parents):
    prev = data/PREVIOUS
    pin(prev/'leaves-11.tsv', PRIOR_HASH)
    pin(parents, PARENT_HASH)
    panel = ledger(prev, 11)
    ordered = sorted(panel, key=lambda k: (-panel[k][2], k))[:96]
    witnesses = {location(r):r['witness'] for r in records(parents)}
    check(len(panel)==1126 and sorted(witnesses)==sorted(ordered), 'wrong parents')
    return panel, ordered, witnesses


def seal(data, parents, out):
    panel, ordered, witnesses = read_panel(data, parents)
    out.mkdir(exist_ok=True, parents=True)
    check(not (out/'lock.tsv').exists() and not (out/'seal.sha256').exists(), 'existing lock')
    supports = Supports(Atlas(Bank(data)))
    main_rows, other, costs, draws = [], [], [], []
    with (out/'features.tsv').open('x') as stream:
        writer = csv.writer(stream, delimiter='\t', lineterminator='\n')
        writer.writerow(COLUMNS.split())
        for parent, key in enumerate(ordered, 1):
            cond = Conditions(supports.atlas.b, *panel[key][:2])
            cond.strengthen()
            point = verify_primal(supports.atlas.b, cond, witnesses[key])
            proposed, features = rank(supports, cond, point, parent)
            writer.writerows(features)
            for name, ids in proposed.items():
                append(main_rows if name in METHODS else other, (parent,*key), name, ids)
            random_menu(draws,(parent,*key),proposed['direct'])
            costs.append([parent, *key, *(supports.last[x] for x in METERS.split())])
            print(parent, len(features), supports.last['misses'], flush=True)
    table(out/'work.tsv', 'parent box piece path ' + METERS, costs)
    table(out/'extra.tsv', FORMAT, other)
    table(out/'draws.tsv', FORMAT, draws)
    table(out/'lock.tsv', FORMAT, main_rows)
    manifest = [(out/f, f) for f in ('lock.tsv','extra.tsv','work.tsv','features.tsv','draws.tsv')]
    manifest.extend([(parents, 'proof/parents.tsv'), (data/PREVIOUS/'leaves-11.tsv','A21/leaves-11.tsv')])
    for name in ('a22_modes.py','a22_modes_protocol.txt','a21_modes.py',
                 'a19_repack_rows.py','a20_crossprice.py','a20_separate.py'):
        manifest.append((Path(__file__).with_name(name),'code/'+name))
    with (out/'seal.sha256').open('x') as stream:
        for path, name in manifest:
            print(digest(path),' '+name,file=stream)
    print('lock', digest(out/'lock.tsv'))
    print('seal', digest(out/'seal.sha256'))


if __name__ == '__main__':
    seal(*map(Path,sys.argv[1:]))
