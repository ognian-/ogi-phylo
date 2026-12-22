"""Recheck A18 controls, retain exact integers and emit the d10 pin ledger."""
from collections import Counter
from itertools import product, permutations
from pathlib import Path
from shutil import copyfile
from sys import argv

from a15_founder import Experiment
from a17_expand_report import sha, read, rows
from optimal import check
from signals import measurements


def topology_checks():
    # Five terminal ports have one central singleton and two cherries.
    # A swap replaces a member of one cherry by the singleton.
    def key(t):
        a,b,c,d,e = t
        return frozenset((frozenset((a,b)), frozenset((c,d))))

    def rooted(t, exterior):
        a,b,c,d,e = t
        if e == exterior:
            return ((a,b),(c,d)), e
        if a == exterior or b == exterior:
            return (((c,d),e), b if a == exterior else a), exterior
        return (((a,b),e), d if c == exterior else c), exterior

    def score(node, digits):
        if type(node) is int:
            return digits[node], 0
        x,p = score(node[0],digits)
        y,q = score(node[1],digits)
        return (x & y or x | y), p+q+(not x & y)

    shapes = {key(t): t for t in permutations(range(5))}
    base = key(range(5))
    adjacent = lambda a,b: len(a & b)==1
    end = {z for y in shapes if adjacent(base,y) for z in shapes if adjacent(y,z) and not base & z}
    check(len(shapes)==15 and len(end)==8, 'two-move enumeration')
    for digits in product((1,2,3), repeat=5):
        for t in shapes.values():
            check(len({score(rooted(t,q),digits)[1] for q in t})==1, 'reroot')


def group(record):
    return tuple(int(record[k]) for k in ('shape','bridges','ending','clades'))


def collect(root, out):
    topology_checks()
    experiment = Experiment(root)
    prefix='d10-expand'
    original=rows(out/'paths.tsv')
    matched=rows(out/'matched/paths.tsv')
    upward=Counter(group(r) for r in original if r['first']=='630')
    check(len(original)==10704 and len(matched)==2512 and
          upward==Counter(group(r) for r in matched), 'unmatched controls')
    check(all(r['final']=='629' for r in original+matched) and
          all(r['first']=='629' for r in matched), 'wrong paths')
    with (out / f'{prefix}-strata.tsv').open('w') as stream:
        print('balanced','bridge','ending','clades','per_arm',sep='\t',file=stream)
        for tag,n in sorted(upward.items()):
            print(*tag,n,sep='\t',file=stream)
    prices=rows(out/'prices.tsv')
    check(prices==rows(out/'matched/prices.tsv') and
          sum(int(r['orientations']) for r in prices)==12000000 and
          min(int(r['final']) for r in prices)==629, 'contact prices')
    copyfile(out/'prices.tsv', out / f'{prefix}-prices.tsv')
    screen,=rows(out/'screen.tsv')
    check(int(screen['windows'])*8==int(screen['orientations']), 'orientation count')
    copyfile(out/'screen.tsv', out / f'{prefix}-screen.tsv')
    files=[out/'obs.txt']
    for stem in ('panels','exterior'):
        with (out / f'{prefix}-{stem}.tsv').open('w') as stream:
            for i,base in enumerate((out,out/'matched')):
                values=rows(base / f'{stem}.tsv')
                if not i:
                    print('study',*values[0],sep='\t',file=stream)
                for row in values:
                    print('matched' if i else 'novel',*row.values(),sep='\t',file=stream)
    with (out / f'{prefix}.tsv').open('w') as stream:
        for i,base in enumerate((out,out/'matched')):
            data=read(base/'both/RESULT.json')
            panel=rows(base/'both/batches.tsv')[0]
            producer,verifier=(read(base / f'both-{k}.json') for k in ('produce','verify'))
            check(data['complete'] and producer['complete'] and verifier['complete'] and
                  verifier['operation']=='verify-symbolic' and not data['global_coverage'], 'unfinished')
            witness=base/'both'/data['witness']
            cost,_,masks,_=measurements(witness,experiment.ranks,experiment.identity,experiment.columns)
            check(sha(witness)==data['witness_sha256'] and cost==data['score']==629 and
                  len(masks)==593,'witness')
            counts={r['panel']:int(r['trees']) for r in rows(base/'panels.tsv')}
            check(counts['flat']+counts['up']-counts['intersection']==counts['literal_union'] and
                  counts['literal_union']<=counts['both']==int(panel['optimum'])==int(data['named_count']),
                  'wrong union')
            inputs={'work':producer['work'],'peak_bytes':producer['peak_bytes'],
                    'elapsed_ns':producer['elapsed_ns'],'verify_work':verifier['work'],
                    'verify_peak':verifier['peak_bytes'],'verify_ns':verifier['elapsed_ns']}
            if not i:
                print('study',*panel,*inputs,'witness_score',sep='\t',file=stream)
            print('matched' if i else 'novel',*panel.values(),*inputs.values(),cost,sep='\t',file=stream)
            files.extend(sorted((base/'both').glob('*')))
            files.extend(sorted(base.glob('*.tsv')))
    with (out / f'{prefix}.sha256').open('w') as stream:
        for f in files:
            if not f.name.startswith(prefix):
                print(sha(f),' expansion/'+str(f.relative_to(out)),file=stream)


if __name__=='__main__':
    collect(Path(argv[1]),Path(argv[2]))
