"""Independent balance of the global handoff, branch-and-bound and every stage."""
from collections import Counter,defaultdict
from pathlib import Path
import sys
from a19_repack import records,check
from a28_reprice import Results,key
from a29_report import LIMITS,STAGE,PRIORITY,DOMAINS,fmt,percent
from a31_audit import reconcile
from a36_proof import incoming,PANEL,saved

STAGES = 'prior seed roots signed bands shallow start integer finish inner'.split()


def remainder(data,ranks):
    old = saved(data)[1303]
    return {n:(old.pending.copy(),old.last) if n==1303 else (['0'],None) for n in ranks}


def balance(root,data,verify,ranks=PANEL,source=incoming,init=remainder,seed=63,extra=383,splits=144):
    old_rows,children = source(data)
    old = {int(r['rank']):int(r['effective']) for r in old_rows}
    keys = {int(r['rank']):key(r) for r in old_rows}
    pay = list(records(root/'d10-targets.tsv'))
    check(tuple(int(r['rank']) for r in pay)==ranks and
          all(key(r)==keys[int(r['rank'])] for r in pay),'wrong queue')

    def write(name,columns,lines):
        out = Results(root/(name+'.tsv'),columns,verify)
        for t in lines:
            check(len(columns.split())==len(t),'wrong '+name+' columns')
            out.add(t)
        out.finish()

    pending = init(data,ranks)
    costs = defaultdict(Counter)
    damaged = 0
    for prefix,budget in [('seed-',seed),('',extra)]:
        prices = iter(records(root/(prefix+'prices.tsv')))
        current = Counter()
        for r in records(root/(prefix+'visits.tsv')):
            n = int(r['rank'])
            stack,last = pending[n]
            trail = [next(prices) for _ in range(int(r['spent']))]
            check(key(r)==keys[n] and r['arm']==('seed' if prefix else 'carry'),'wrong visit')
            for corrupt in [dict(trail[0],branch='X'),dict(trail[0],pivots=-1)]:
                try:
                    reconcile(r,[corrupt,*trail[1:]],stack.copy(),last)
                except AssertionError:
                    damaged += 1
                else:
                    raise ValueError('bad price accepted')
            reconcile(r,trail,stack,last)
            pending[n] = stack,r
            current[n] += len(trail)
            costs[n].update({k:int(r[k]) for k in ('spent','pivots','splits','closed','point')})
            check(current[n]<=budget,'overpaid address')
        check(next(prices,None) is None and (not prefix or tuple(current)==ranks),'unused prices')
    stacklines = []
    summary = []
    for r in pay:
        n = int(r['rank'])
        stack,last = pending[n]
        check(len(stack)==int(r['pending']) and r['point']==last['point'] and
              (bool(stack) or not int(r['integer'])),'lost integer cover')
        stacklines.extend((n,*keys[n],b,int(j==len(stack)-1 and int(r['point'])))
                          for j,b in enumerate(stack))
        z = costs[n]
        summary.append((n,*keys[n],*(z[h] for h in ('spent','pivots','splits','closed','point')),len(stack)))
    write('d10-stack','rank box piece path branch terminal',stacklines)
    write('d10-work','rank box piece path nodes pivots splits closed points left',summary)
    last = old
    stage = []
    for tag in STAGES:
        now = old|{int(r['rank']):int(r[tag]) for r in pay}
        check(now.keys()==old.keys() and all(0<=now[n]<=last[n]<=old[n] for n in old)
              and (tag!='prior' or now==old),'non-monotone handoff')
        stage.append((tag,sum(now[n]<old[n] for n in ranks),sum(not now[n] for n in ranks),
                      sum(now[n] for n in ranks),sum(now.values())))
        print(tag,fmt(stage[-1][-1]),stage[-1][1:3],percent(stage[-1][-1],sum(old.values())),flush=True)
        last = now
    write('d10-stages',STAGE,stage)

    previous = sum(int(r['roots']) for r in pay)
    actions = list(records(root/'d10-actions.tsv'))
    for i,r in enumerate(actions,1):
        n = int(r['rank'])
        current = int(r['total'])
        check(n in ranks and int(r['step'])==i and 0<=current<=previous and
              int(r['prior'])>=int(r['after']),'bad split')
        previous = current
    check(len(actions)==splits and previous==sum(int(r['signed']) for r in pay),'wrong signed bill')
    for phase,before,plain,final in [('start','bands','start','start'),('finish','integer','finish','inner')]:
        table = defaultdict(list)
        for r in records(root/f'd10-{phase}.tsv'):
            table[int(r['rank'])].append(r)
        for r in pay:
            if int(r[before]):
                x = table.pop(int(r['rank']))
                check(x[-1]['before']==r[before] and x[-1]['plain']==r[plain] and
                      x[-1]['final']==r[final] and (phase!='start' or x[0]['plain']==r['shallow']),
                      'wrong last intersection')
        check(not table,'unexpected profiles')

    answer = last
    write('limits',LIMITS,((n,*keys[n],old[n],answer[n]) for n in old))
    live = sorted([n for n in old if answer[n]],key=lambda n:(-answer[n],keys[n]))
    position = {n:k for k,n in enumerate(live,1)}
    totals,counts = Counter(),Counter()
    domains = []
    addresses = set()
    for r in children:
        n = int(r['rank'])
        sig = n,key(r)
        check(sig not in addresses and keys[n]==(*key(r)[:2],r['parent']) and int(r['arithmetic'])>0,
              'wrong signed child')
        addresses.add(sig)
        totals[n] += int(r['arithmetic'])
        if n in position:
            domains.append((position[n],n,r['box'],r['piece'],r['parent'],r['path'],r['arithmetic']))
            counts[n] += 1
    check(counts.keys()==position.keys() and all(0<=answer[n]<=v<=totals[n] for n,v in old.items()),
          'lost signed domain or cap')
    write('domains',DOMAINS,domains)
    total = sum(answer.values())
    write('d10-priorities',PRIORITY,
          ((position[n],n,*keys[n],counts[n],percent(total-answer[n],total),
            percent(total-sum(answer[j] for j in live[:position[n]]),total),answer[n]) for n in live[:32]))
    print(len(live),'positive parents',len(domains),'signed addresses',damaged,'corruptions rejected')


if __name__=='__main__':
    balance(Path(sys.argv[1]),Path(sys.argv[2]),'--check' in sys.argv)
