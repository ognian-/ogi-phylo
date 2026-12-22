"""Price every violated empty-join triple at each newly observed point."""
from argparse import ArgumentParser
from pathlib import Path
import subprocess

from a19_repack import check, records, table
from a19_repack_branch import ledger
from a19_repack_rows import Bank, parse_terms
from a20_crossprice import Atlas
from a20_separate import UNIT
from a21_forecast_oracle import Domain, FIELDS, encode, decode
from a22_modes import location
from a22_modes_grade import save
from a23_modes_checks import validate
from a23_modes_fresh import load, seed
from a23_modes_grade import panels

MAX_QUERIES = 6


def missing(binary,model,point):
    events = []
    alternatives = {}
    clades = {}
    for i,c in model.gaps(point).items():
        if c<UNIT:
            opts = model.live(i)
            check(opts and 0<=c==int(c), 'unpaid or fractional unary')
            ids = [alternatives.setdefault(t,len(alternatives)) for t in opts]
            events.append((i,int(c),len(ids),*ids))
    bodies = []
    for option in alternatives:
        indices = [clades.setdefault(x,len(clades)) for x in model.atlas.decode(option)]
        bodies.append((len(indices),*indices))
    split = [(model.bank.bit[x].bit_length()-1,format(model.bank.rule(x),'x')) for x in clades]
    data = [(len(split),len(bodies),len(events)),*split,*bodies,*events]
    payload = ''.join(' '.join(map(str,row))+'\n' for row in data)
    output = subprocess.run([binary],input=payload,text=True,stdout=subprocess.PIPE,check=True)
    lines = output.stdout.splitlines()
    tests,size = map(int,lines.pop().split())
    offered = {tuple(sorted(map(int,r.split()))) for r in lines}
    check(len(offered)==size,'duplicate proposal')
    return offered,tests


def screen(data,run,out,binary,fit):
    old,_,banks,menus = validate(data,run,out)
    wave = ledger(run/'proof',14)
    problem = Atlas(Bank(data))
    main,other = load(out,'aux'),load(out,'aux-siblings')
    scope,prices = main[0]|other[0],main[1]|other[1]
    endpoints = {location(r):r for r in records(out/'fresh-prices.tsv',FIELDS.split())}
    fixed = {location(r) for r in records(out/'d10-modes-fresh.tsv') if r['status']=='fixed'}
    report,proposals,receipts,excluded = [],[],[],[]
    if not fit:
        source = records(run/'modes/hidden-prices.tsv',FIELDS.split())
    count = 0
    for label,n,k,control,first in panels(run,out,old,banks,menus):
        if k not in fixed:
            continue
        model = Domain(problem,wave[k])
        model.pair_rows = decode(control['clauses'])
        if k in endpoints:
            point = parse_terms(endpoints[k]['witness'])
            active = {q for q in decode(endpoints[k]['clauses']) if len(q)==3}
        else:
            point = seed(scope[k],dict(pairs=control,first=first,**prices.get(k,{})))
            active = {q for q in banks[n] if model.classify(q)=='shared'}
        for t in range(1,MAX_QUERIES+2):
            new,tests = missing(binary,model,point)
            check(not active&new and all(model.classify(q)=='shared' for q in new),
                  'repeated or invalid triangle')
            if t==1:
                proposals.extend((label,n,*k,*q) for q in sorted(new))
            if not new or t==MAX_QUERIES+1:
                status = 'capped' if new else 'fixed'
                report.append((label,n,*k,t,tests,len(active),len(new),status,'-',0,0))
                break
            active.update(new)
            head = (n,*k,'hidden'+str(t))
            row = model.solve(head,active) if fit else next(source)
            strict,proof = model.verify(head,active,row)
            receipts.append(tuple(row.values()))
            status = 'strict' if strict else 'continue'
            receipt = encode(sorted(proof)) if strict else '-'
            report.append((label,n,*k,t,tests,len(active),len(new),status,receipt,row['rounds'],row['pivots']))
            if strict:
                check(set(proof)&new,'not a new proof')
                excluded.append(k)
                print('new',n,k,t,receipt,flush=True)
                break
            point = parse_terms(row['witness'])
        count += 1
        if count%4==0:
            print(label,count,'fit',len(receipts),'new',len(excluded),'last',status,flush=True)
    check(count==len(fixed) and (fit or next(source,None) is None),'missing address or leftover prices')
    table(out/'d10-modes-hidden.tsv','cohort parent box piece path iteration tested active fresh status '
          'paid rounds pivots',report)
    table(out/'hidden.tsv','cohort parent box piece path i j k',proposals)
    table(out/'hidden-prices.tsv',FIELDS,receipts)
    table(out/'hidden-excluded.tsv','box piece path',sorted(excluded))
    save(out,run,'hidden',['d10-modes-hidden.tsv','hidden.tsv','hidden-excluded.tsv',
                          'hidden-prices.tsv','fresh.sha256'],[])
    print('terminals',count,'models',len(receipts),'new',len(excluded))


if __name__ == '__main__':
    p = ArgumentParser(description=__doc__)
    for name in ('data','run','out','binary'):
        p.add_argument(name,type=Path)
    p.add_argument('--fit',action='store_true')
    screen(**vars(p.parse_args()))
