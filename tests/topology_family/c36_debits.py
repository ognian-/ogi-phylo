"""Independent accounting from changed cells up to all signed classes.

The producer recomputes regional and box totals. This check starts with
old credits and subtracts each actual reduction, independently of queries.
"""
from collections import Counter
from pathlib import Path
import sys
from a26_marked import read,key,check
from a35_d6 import premises,terms
from a36_d6_report import load,TASKS


def values(r,fields):
    return tuple(int(r[q])for q in fields.split())


def small(build):
    from a35_d6_check import junctions
    from a36_d6 import compile_star
    compile_star(build)
    stats=Counter()
    junctions(build,stats)
    check(stats==Counter(junctions=16,left_trees=15720,accept=1951,reject=13769,right_trees=120),
          'different literal control')
    print('Sparse and dense junctions agree with literal trees',dict(stats),flush=True)


def d2(old,now):
    caps = {int(r['box']):int(r['best']) for r in read(old,'d2-upper.tsv')if r['box']!='all'}
    check(len(caps)==97,'changed d2 population')
    rebates = Counter()
    seen = set()
    live = {}
    for q in read(now,'d2-quotes.tsv'):
        step,box = values(q,'step box')
        k = values(q,'box fee group primary slack')
        n,prior,price,chosen = values(q,'ways incumbent proposed selected')
        check((step,k) not in seen and n>0 and min(prior,price)==chosen>=0,'invalid quote')
        check(live.get(k,(n,prior))==(n,prior),'discontinuous quote')
        live[k] = n,chosen
        seen.add((step,k))
        rebates[step,box] += n*(prior-chosen)
    for r in read(now,'d2-actions.tsv'):
        step,box,x,y,save = values(r,'step box before after saved')
        check(caps[box]==x and x-y==save==rebates.pop((step,box),0) and y>=0,'d2 step')
        caps[box] = y
    check(not rebates,'unassigned d2 debit')
    n = len(caps)
    total = sum(caps.values())
    for z in read(now,'d2-upper.tsv'):
        b = z['box']
        check((total if b=='all' else caps.pop(int(b)))==int(z['best']),'d2 receipt')
    check(not caps and n==97,'d2 missing box')
    print(n,'d2 parents',len(seen),'quotes',total,flush=True)


def d6(data,old,now,saved,stages=TASKS):
    p,_ = premises(data)
    prior = {key(r):int(list(r.values())[-1])for r in read(old,'d6-ledgers.tsv')}
    regional = {(key(r),int(r['extra'])):int(list(r.values())[-1])for r in read(old,'d6-receipts.tsv')}
    prices = {(key(r),int(r['rank'])):r for r in read(now,'d6-rows.tsv')}
    check(len(prices)==len(read(now,'d6-rows.tsv')) and len(prior)==552,'population or duplicate')
    names = ('previous',*stages)
    expected = {a:[v]*len(names)for a,v in prior.items()}
    bills = Counter()
    held = Counter()
    steps = Counter()
    rows = len(prices)
    for t in terms(p,True):
        k = t.r,t.i
        if k not in prices:
            continue
        r = prices.pop(k)
        check(values(r,'left right extra measured_key full_key rhs room multiplier')==
              (t.x,t.y,t.e,t.measured,t.left,t.rhs,t.room,t.weight),'d6 cell address')
        v = tuple(int(r[name])for name in names)
        check(v[0]==saved.get(k,t.previous) and all(a>=b>=0 for a,b in zip(v,v[1:])),
              'changed d6 term')
        held[t.r,t.e] += v[0]
        for j,(a,b) in enumerate(zip(v,v[1:]),1):
            steps[j] += int(a>b)
            bills[t.r,t.e,j] += v[0]-b
    check(not prices,'unmatched d6 cells')
    for r in read(now,'d6-receipts.tsv'):
        region,e = key(r),int(r['extra'])
        mass = regional.pop((region,e))
        check(mass>=held.pop((region,e),0) and int(r['previous'])==mass,'d6 reserve')
        low = min(p.meta[a]for a in p.aliases[region])
        for j,label in enumerate(stages,1):
            debit = bills.pop((region,e,j),0)
            check(mass-debit==int(r[label])>=0,'d6 regional credit')
            for a in p.aliases[region]:
                shift = low+e-p.meta[a]
                if 0<=shift<len(p.copies[a]):
                    expected[a][j]-=p.ways[a]*p.copies[a][shift]*debit
    check(not held and not regional and not bills,'lost d6 account')
    actual = {key(r):[int(r[k])for k in names] for r in read(now,'d6-ledgers.tsv')}
    check(actual==expected,'d6 alias debit')
    totals = list(map(sum,zip(*actual.values(),strict=True)))
    z, = read(now,'d6-final.tsv')
    check([int(z[k])for k in names]==totals,'d6 totals')
    for i,(name,step) in enumerate(zip(stages,read(now,'d6-actions.tsv'),strict=True),1):
        check(step['step']==name and values(step,'rows before after saved')==
              (steps[i],totals[i-1],totals[i],totals[i-1]-totals[i]),'d6 action')
    print(len(prior),'d6 classes',rows,'terms',totals[-1],flush=True)


if __name__=='__main__':
    if sys.argv[1]=='small':
        small(Path(sys.argv[2]))
        sys.exit()
    data,raw = map(Path,sys.argv[1:])
    old,active,_ = load(data)
    d2(old.parent/'d2',raw/'d2')
    d6(data,old,raw/'d6',active)
