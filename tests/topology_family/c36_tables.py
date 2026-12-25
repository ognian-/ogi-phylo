"""Assemble the public subset and reconcile the six distinct populations."""
from collections import Counter
import csv
from decimal import Decimal
from pathlib import Path
import shutil
import sys
from optimal import check
from campaign import table

SITE=Path(__file__).resolve().parents[2]/'publication'


def rows(path):
    with path.open() as f:
        return list(csv.DictReader(f,delimiter='\t'))


def one(base,name):
    x,=rows(base/(name+'.tsv'))
    return x


def bounds(previous,now,name,keys):
    def index(path):
        values={}
        total=None
        for row in rows(path/(name+'.tsv')):
            v=int(list(row.values())[-1])
            if row['box']=='all':
                total=v
                continue
            tag=tuple(row[k] for k in keys)
            check(tag not in values and 0<=v,'repeated term')
            values[tag]=v
        check(total is None or total==sum(values.values()),'wrong total')
        return values
    old,current=map(index,(previous,now))
    check(old.keys()==current.keys() and len(old)==(97 if len(keys)==1 else 552),'population size')
    for r in rows(now/(name+'.tsv')):
        if r['box']=='all':
            continue
        tag=tuple(r[k] for k in keys)
        check(old[tag]==int(r['previous'])>=current[tag],'invalid inheritance')
    return sum(old.values()),sum(current.values())


def frontier(previous,now,number):
    score=rows(now/'scores.tsv')
    check(score==rows(previous/'scores.tsv') and len(score)==10,'regression scores')
    scores={r['case']:(int(r['lower']),int(r['tree'])) for r in score}
    check([scores[k] for k in ('d2','d6','d10')]==[(493,493),(853,853),(628,629)],'frontier labels')
    old={(r['case'],r['population']):int(r['current']) for r in rows(previous/'frontier.tsv')}
    initial=old['d10','candidate_upper']
    stages=rows(now/'d10-stages.tsv')
    costs=[int(r['effective']) for r in stages]
    check(costs[0]==initial and costs==sorted(costs,reverse=True) and costs[-1]>0 and
          len({int(r['effective'])-int(r['target_total']) for r in stages})==1,'wrong 628 balance')
    assert all(int(r['gap'])==int(r['tree'])-int(r['lower'])>=0 for r in score)
    yield 'd2',493,'optimal_upper',*bounds(previous,now,'d2-upper',['box'])
    yield 'd6',853,'optimal_upper',*bounds(previous,now,'d6-ledgers',['box','class'])
    yield 'd10',628,'candidate_upper',initial,costs[-1]
    direct=one(now,f'b{number}-enrich-result')
    anchor=one(previous,f'b{number-1}-enrich-result')
    value=int(direct['total'])
    n=int(anchor['total'])
    check(direct['score']=='629' and int(direct['common'])==n and int(direct['lost'])==0 and
          n+int(direct['new'])==value,'lost price-629 permissions')
    yield 'd10',629,'constructed_lower',n,value
    two=one(now,'d10-distance-coverage')
    first=old['d10','safe_starts_2']
    check(two['score']=='629' and int(two['strict_at_radius_two'])==0 and
          first==int(two['previous']) and int(two['trees'])==n==first+int(two['additional']),'radius two')
    yield 'd10',629,'safe_starts_2',first,n
    u=one(now,'d10-distance-union')
    before,after=int(u['previous']),int(u['trees'])
    check(u['score']=='629' and int(u['strict_at_radius_three'])==0 and
          before==old['d10','safe_starts_3'] and 0<int(u['old_replaced'])<before and
          int(u['final'])-int(u['old_replaced'])==int(u['additional']) and
          before+int(u['additional'])==after and after+int(u['uncertified_at_three'])==n,'radius three')
    yield 'd10',629,'safe_starts_3',before,after


def ledger(dest,number):
    prior=SITE/f'A{number-1}-B{number-1}'
    old={(r['case'],r['population']):int(r['current']) for r in rows(prior/'frontier.tsv')}
    movements=[]
    for case,score,kind,before,after in frontier(prior,dest,number):
        check(old.pop((case,kind))==before and before>0 and after>0,'unanchored population')
        factor=Decimal(before)/after if kind.endswith('_upper') else Decimal(after)/before
        check(factor>=1,'regressed frontier')
        movements.append((case,score,kind,before,after,format(factor,'.8f')))
        print(case,score,kind,format(Decimal(after),'.9E'),format(Decimal(after)*100/before-100,'+.6f'))
    check(not old,'unreported population')
    table(dest/'frontier.tsv','case score population previous current factor',movements)


def collect(raw,heavy,dest,n=36):
    dest.mkdir(exist_ok=True,parents=True)
    def include(f,alias=None):
        target=dest/(alias or f.name)
        check(f.is_file() and not target.exists(),str(target))
        shutil.copyfile(f,target)
    include(raw/'scores/scores.tsv')
    for part in ('d2','d6','symbolic','distance','proof','leaf','unified','obstructions'):
        for f in sorted((raw/part).glob('*.tsv')):
            if part=='d6' and f.name=='d6-rows.tsv':
                continue
            if part=='proof' and (not f.name.startswith('d10-') or f.stat().st_size>370000):
                continue
            if part=='leaf' and not f.name.endswith('minority.tsv'):
                continue
            if part=='obstructions' and f.name.endswith('-path.tsv'):
                continue
            if part=='unified' and (f.stat().st_size>320000 or f.name=='catalogue.tsv'):
                continue
            name=f.name
            if part=='obstructions' and not name.startswith('u'):
                name=f'u{n}-'+name
            include(f,name)
    include(raw/'unified/catalogue.tsv',f'u{n}-build-time.tsv')
    for name in ('protocol.sha256','registered.txt'):
        include(raw/'unified'/name,f'u{n}-'+name)
    enc=heavy/'enrichment'
    for f in sorted(enc.iterdir()):
        if f.suffix=='.tsv' and f.stat().st_size<290000 or f.name in ('lock.sha256','holdout.sha256'):
            include(f,f'b{n}-enrich-'+f.name)
    for f in sorted((heavy/'distance').glob('V-*.tsv')):
        if f.stat().st_size<250000:
            include(f,'d10-next-'+f.name[2:])
    for f in sorted((raw/'replies').glob('*')):
        if f.is_file():
            include(f,f'b{n}-reply-'+f.name)
    for f in sorted((heavy/'replies').glob('reply-*.tsv')):
        if f.stat().st_size<270000 and not f.name.endswith('-remote.tsv'):
            include(f,f'b{n}-'+f.name)
    for f in sorted((heavy/'replies').glob('test-*/*.tsv')):
        include(f,f'b{n}-'+f.parent.name+'-'+f.name)
    for f in sorted((heavy/f't{n}').glob('*.tsv')):
        if f.stat().st_size<240000:
            include(f)
    for f in sorted((heavy/'temporal/analysis').glob('t35-*.tsv')):
        if f.stat().st_size<130000:
            include(f,f't{n}-live-'+f.name[4:])
    ledger(dest,n)


if __name__=='__main__':
    if not __debug__:
        sys.exit('assertions required')
    collect(*map(Path,sys.argv[1:4]))
