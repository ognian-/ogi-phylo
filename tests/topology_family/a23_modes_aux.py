"""Price sealed diagnostic menus and the complete two-view bank.

All comparisons retain full indexed-pair separation. The pooled and bank
artifacts and the prefix-informed reranking are exploratory controls.
"""
from argparse import ArgumentParser
from collections import defaultdict
from fractions import Fraction
from pathlib import Path

from a19_repack import check, records, table
from a19_repack_branch import ledger
from a19_repack_rows import Bank, parse_terms
from a20_crossprice import Atlas
from a20_separate import UNIT
from a21_forecast import offer_status, work
from a21_forecast_oracle import Domain, FIELDS, encode, decode
from a22_forecast import atlas, jobs
from a22_forecast_grade import CASES
from a22_forecast_reuse import Library
from a22_modes import location
from a22_modes_grade import save
from a23_forecast import load_control, views
from a23_modes import BUDGET, EXTRA, METHODS, WIDTH
from a23_modes_checks import validate

AUX = ('bank','pooled','refreshed',*EXTRA,*METHODS[5:])


def plans(n,pool,menus,sibling):
    collected = {m:menus[n,m] for m in (*METHODS,*EXTRA)}
    orders = dict(bank=sorted(pool),pooled=sorted(set().union(*collected.values())))
    head = collected['matched'][:WIDTH]
    if not sibling:
        orders.update({m:collected[m] for m in (*EXTRA,*METHODS[5:])})
    return head,orders


def task(item):
    n,k,region,pairs,first,head,orders,features,cached,sibling = item
    domain = Domain(atlas(),region)
    strict,gap = domain.verify((n,*k,'pairs'),frozenset(),pairs)
    check(not strict, 'no pair point')
    domain.pair_rows = decode(pairs['clauses'])
    bank = {q:offer_status(domain,gap,q) for q in orders['bank']}
    active = frozenset(q for q,(status,_) in bank.items() if status=='shared')
    closed,current = domain.verify((n,*k,'first'),active.intersection(head),first)
    lib = Library(domain,active)
    lib.add('pairs',pairs)
    lib.add('first',first)
    seq = ['bank','pooled']
    if not sibling:
        # Exploratory reranking sees a new LP point. This is an upper
        # comparison on available information, not an optimal policy.
        if closed:
            orders['refreshed'] = head
        else:
            def priority(q):
                c,loss = features[q]
                deficit = max(0,UNIT-sum(current[i] for i in q))
                return (-round(deficit*c*(.5+.5*loss),2),q)
            rest = sorted(active-set(head),key=priority)
            orders['refreshed'] = (head+rest)[:BUDGET]
        seq = list(AUX)
    output,prices = [],[]
    if cached is not None:
        source = iter(cached)
    for method in seq:
        menu = orders[method]
        valid = active.intersection(menu)
        dead = sum(bank[q][0]=='dead' for q in menu)
        pair = sum(bank[q][0]=='pair' for q in menu)
        hits = sum(bank[q][1]>0 for q in valid)
        check(len(valid)+dead+pair==len(menu), 'repeated or invalid acquisition')
        answer = lib.find(valid)
        cost = (0,0,0,0)
        if answer is None:
            label = (n,*k,method)
            row = domain.solve(label,valid) if cached is None else next(source)
            domain.verify(label,valid,row)
            lib.add(method,row)
            prices.append(tuple(row.values()))
            cost = work(row)
            answer = ('solve',method,'-',Fraction(0))
        strict,paid,discount,value,scale = lib.certify(valid,answer)
        kind,left,right,ratio = answer
        output.append((n,*k,method,len(menu),len(valid),dead,pair,hits,int(strict),left,kind,
                       encode(sorted(paid)),right,ratio.numerator,ratio.denominator,discount,
                       value,scale,*cost))
    if cached is not None:
        check(next(source,None) is None,'unconsumed supplementary fit')
    verdicts = {r[4]:r[10] for r in output}
    check(verdicts['bank']==max(verdicts.values()) and
          verdicts['pooled']>=max(v for m,v in verdicts.items() if m not in ('bank','refreshed')) and
          min(verdicts.values())>=int(closed),'monotonicity failure')
    return prices,output


def acquire(data,run,out,siblings,fit,workers):
    old,_,banks,menus = validate(data,run,out)
    wave = ledger(run/'proof',14)
    population = views(old,wave)[int(siblings)]
    control = 'siblings' if siblings else 'control'
    first = 'siblings-first' if siblings else 'first'
    prefix = 'aux-siblings' if siblings else 'aux'
    root = run/'forecast'
    controls = load_control(root,control)
    heads = load_control(root,first)
    check(controls.keys()==population.keys() and
          heads.keys()=={k for k,r in controls.items() if r['strict']=='0'},'incomplete control set')
    features = defaultdict(dict)
    for r in records(out/'features.tsv'):
        features[int(r['parent'])][tuple(int(r[x]) for x in 'ijk')] = (float(r['capacity']),float(r['support']))
    source = defaultdict(list)
    path = prefix+'-prices.tsv'
    if not fit:
        for r in records(run/'modes'/path,FIELDS.split()):
            k = location(r)
            check(k in heads and int(r['parent'])==population[k], 'wrong supplementary signed address')
            source[k].append(r)
    worklist = []
    for k,r in heads.items():
        n = population[k]
        head,orders = plans(n,banks[n],menus,siblings)
        worklist.append((n,k,wave[k],controls[k],r,head,orders,features[n],None if fit else source[k],siblings))
    problem = Atlas(Bank(data))
    receipts,cases,excluded = [],[],[]
    for i,(prices,output) in enumerate(jobs(problem,task,worklist,workers),1):
        receipts.extend(prices)
        cases.extend(output)
        if output[0][10]:
            excluded.append(output[0][1:4])
        if i%4==0 or i==len(worklist):
            print(prefix,i,'of',len(worklist),'fits',len(receipts),'closed',len(excluded),flush=True)
    table(out/path,FIELDS,receipts)
    table(out/(prefix+'-cases.tsv'),CASES,cases)
    table(out/(prefix+'-excluded.tsv'),'box piece path',sorted(excluded))
    save(out,run,prefix,[path,prefix+'-cases.tsv',prefix+'-excluded.tsv'],
         ['proof/leaves-14.tsv','forecast/'+control+'-prices.tsv','forecast/'+first+'-prices.tsv'])


if __name__ == '__main__':
    p = ArgumentParser(description=__doc__)
    for name in ('data','run','out'):
        p.add_argument(name,type=Path)
    p.add_argument('--siblings',action='store_true')
    p.add_argument('--fit',action='store_true')
    p.add_argument('--workers',type=int,default=1)
    acquire(**vars(p.parse_args()))
