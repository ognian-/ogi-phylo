"""Reconcile d10 count reductions independently using only the archived integers."""
from collections import Counter
import csv
from pathlib import Path
import sys


def require(ok, message):
    if not ok:
        raise ValueError(message)


def rows(path):
    with path.open() as stream:
        yield from csv.DictReader(stream, delimiter='\t')


def key(r):
    return int(r['box']), int(r['piece']), r['path']


def unique(path):
    result = {}
    for r in rows(path):
        x = key(r)
        require(x not in result, f'duplicate {x} in {path}')
        result[x] = r
    return result


def check_balance(proof, data):
    modes = proof.parent/'modes'
    base = unique(data/'larch3-A24-B24.zSsgzIxi/proof/origins-16.tsv')
    counts = {x:int(r['effective']) for x,r in base.items()}
    order = sorted(counts, key=lambda x:(-counts[x],x))
    summary = []

    def stage(name):
        live = [x for x in counts if counts[x]]
        summary.append((name,len({x[0] for x in live}),sum(counts.values())))

    stage('A24')
    for name,file,expected,field in (
        ('panel','d10-portfolio',order[:96],'joint'),
        ('exterior','trace-exterior',order[96:480],'after')
    ):
        changes = unique(proof/(file+'.tsv'))
        require(list(changes)==expected, f'wrong {name} cohort')
        for x,r in changes.items():
            require(counts[x]==int(r['before'])>=int(r[field])>=0, f'invalid {name} update')
            counts[x] = int(r[field])
        stage(name)

    removed = set()
    for name,source in (('transfer','base'),('lift','lift'),('chain','chain')):
        drop = set(unique(modes/(source+'-excluded.tsv')))
        require(drop<=counts.keys() and removed.isdisjoint(drop), 'wrong exclusion scope')
        for x in drop:
            counts[x] = 0
        removed.update(drop)
        stage(name)
    require(removed==unique(modes/'excluded.tsv').keys(), 'unmatched exclusion')
    actual = [(r['stage'],int(r['boxes']),int(r['effective']))
              for r in rows(proof/'d10-frontier.tsv')]
    require(actual==summary, 'wrong sequence of reductions')

    # Rebuild each signed total without the search, polynomial or overlay code.
    # Physical term counts need the separate full recurrence replay.
    totals = Counter()
    for r in rows(proof/'filters.tsv'):
        totals[key(r)] += int(r['coefficient'])*int(r['mass'])
    raw = {x:int(r['mass']) for x,r in unique(proof/'leaves-17.tsv').items()}
    by_parent = Counter()
    for x,r in unique(proof/'origins-17.tsv').items():
        parent = (*x[:2],r['origin'])
        label = r['filter']
        require(parent in counts and label in ('-',x[2]), 'wrong leaf scope')
        size = raw.pop(x)
        value = size if label=='-' else totals.pop(x)
        require(size>=value==int(r['effective'])>0, 'incorrect signed count')
        by_parent[parent] += value
    require(not raw and not totals, 'unreferenced leaves or filters')
    require(dict(by_parent)=={x:m for x,m in counts.items() if m}, 'parent budget mismatch')
    print(f'd10 balance verified for {len(counts)} origins and {len(removed)} exclusions')


if __name__=='__main__':
    check_balance(Path(sys.argv[1]),Path(sys.argv[2]))
