"""Reconcile every fresh d2 chart and its tariff with the A26 97-box ledger."""
from collections import Counter
from functools import cache
from pathlib import Path
import sys

import a27_joint_chain as chain
from a27_joint_bans import RADIX,conditional
import a27_joint_zero as zero
from a15_d2_report import table
from a18_d2 import trees
from a21_joint import joint
from a23_joint_prices import free
from a23_joint_report import best
from a24_d2_verify import packed
from a24_joint_report import PUB,records
from a26_joint_response import price
from a27_joint_menu import fees
from a27_joint_profile import domain,prepare,solve,request,check

PREV = PUB/'A26-B26'
PLAN = PUB/'A27-B27/d2-plan.tsv'
SWAPS = ((424,862),(427,845))


def exchanged(drops):
    check(577 in drops,'missing 91 correction')
    return tuple(i for i in drops if i!=577)


def prior():
    rows = list(records(PREV/'d2-upper.tsv'))
    old = {int(r['box']):int(r['best'])for r in rows if r['box'].isdigit()}
    check(len(old)==97 and 99 in old and sum(old.values())==int(rows[-1]['best']),'A26 assembly')
    return old


def cases(out):
    seen = {107}
    for r in records(PLAN):
        b = int(r['box'])
        check(b not in seen,'duplicate task')
        seen.add(b)
        drops = tuple(map(int,r['grants'].split(','))) if r['grants']!='-' else ()
        jobs = {} if r['charts']=='-' else {q.split('-')[0]:int(q.split('-')[1])
                                           for q in r['charts'].split(',')}
        check(r['group'] in ('direct','boost','scalar') and bool(jobs)==(r['group']!='scalar'),
              'invalid task')
        folder = out/'boost' if r['group']=='boost' else out
        yield b,drops,jobs,folder


def acquire(data,out,build):
    (out/'boost').mkdir()
    (out/'exchange').mkdir()
    for b,drops,jobs,folder in cases(out):
        if not jobs:
            continue
        for key,h in {'00':0,**jobs}.items():
            solve(data,b,drops,key,h,build/'test_topology_family_joint_prices',folder)
        if b==91:
            chain.solve(data,folder,build/'test_topology_family_joint_chain',drops,2)
            fresh = exchanged(drops)
            for key,h in {'00':0,**jobs}.items():
                solve(data,b,fresh,key,h,build/'test_topology_family_joint_prices',out/'exchange',SWAPS)
            chain.solve(data,out/'exchange',build/'test_topology_family_joint_chain',fresh,2,SWAPS)


def measured(data,out,b,drops,jobs,ledger,swaps=()):
    arm = 'exchange' if swaps else 'direct'
    row,parent,g,reserved,small = domain(data,b)
    oracle = prepare(data,b,jobs,swaps)
    failure,steps,proof = oracle.prove([i for i,j in swaps]+list(drops))
    check(failure is None,f'unpaid grant choice {b} {failure}')
    ledger['losses'].extend((b,arm,*q,v)for q,v in sorted(proof.items()))
    if not jobs:
        from a20_d2_once import setup
        from a26_joint_profile import remodel
        changed,_ = remodel(row,parent,drops,(),0)
        junction = setup(changed)[parent]
        hist,_ = joint(junction,[(0,0)],512,0,0)
        volume = Counter({c:v for (c,i,j),v in hist.items()})
    else:
        _,_,_,n = request(data,b,drops,'00',0,swaps)
        raw = packed(out/f'{b}-00-0.json')
        check(all(i==j==p==0 for c,i,j,p in raw),'invalid scalar margin')
        volume = Counter({c:v for (c,i,j,p),v in raw.items()})
    check(sum(volume.values())==trees(len(dict(row['parts'])[parent])),'incomplete primary volume')
    bank = {}
    assigned = {}
    for key,h in jobs.items():
        _,_,marks,n = request(data,b,drops,key,h,swaps)
        for k,m in zip(key,marks):
            check(assigned.setdefault(k,m['remove'])==m['remove'],'changed fee assignment')
        a,d = [len(m['remove'])for m in marks]
        full = free(n,[m['mark'][1:]for m in marks],(a,d),2+h//a,2+h//d,h,True)
        values,measured = Counter(),Counter()
        for (c,i,j,p),v in packed(out/f'{b}-{key}-{h}.json').items():
            measured[i,j,p] += v
            values[c,p] += v
        check(measured==full,'unconditional pair disagreement')
        bank[key] = h,values
    all_sites = [s for q in assigned.values()for s in q]
    check(len(all_sites)==len(set(all_sites)) and not reserved.intersection(all_sites),
          'repeated site price')
    if b==91:
        check(set('413')<=assigned.keys(),'unpriced triple')
        _,_,_,_,marks = chain.request(data,drops,swaps,True)
        bonus = conditional(row,parent,drops,swaps,reserved|set(all_sites),marks,arm,ledger['bonus'])
        full = packed(out/'91-free-2.json')
        measured,values = Counter(),Counter()
        for (c,i,j,t),v in packed(out/'91-413-2.json').items():
            p = price('124',(i,j,t))
            check(1<=min(i,j,t) and p<=2,'invalid triple price')
            measured[0,i,j,t] += v
            values[c,p] += v
        check(measured==full,'triple disagreement')
        typed,better,allowed = Counter(),Counter(),Counter()
        for (c,i,j,t),v in packed(out/'91-ban413-2.json').items():
            flag,u = divmod(c,RADIX)
            typed[u,i,j,t] += v
            if flag>=2:
                continue
            p = price('124',(i,j,t))
            allowed[u,p] += v
            if not flag:
                p += max((k for q,k in zip((i,j,t),bonus)if q==1),default=0)
            if p<=2:
                better[u,p] += v
        check(typed==packed(out/'91-413-2.json'),'tagged chart disagreement')
        bank['413'] = 2,better
    for key,(h,v) in bank.items():
        check(all(0<=p<=h and sum(v[c,l]for l in range(h+1))<=volume[c]for c,p in v),
              'conditional volume exceeded')
        ledger['charts'].append((b,arm,key,h,len(v),sum(v.values())))
    target = row['target']
    costs = fees(data,ledger['out'],b,[] if swaps else ledger['fees'])
    ledger['domains'].append((b,arm,target,len(drops),steps,min(costs),max(volume),
                              max(v-k for v,k in small),len(volume),len(small),len(costs)))
    @cache
    def quote(u,s):
        if s<0:
            return 0
        tables = {k:[raw[u,p]for p in range(h+1)]for k,(h,raw)in bank.items()}
        value,receipt = best(tables,s,volume[u])
        ledger['receipts'].append((b,arm,u,s,value,receipt))
        return value
    def count(dist):
        return sum(quote(u,u+v-k-target-fee)*t*w for u in volume for (v,k),w in small.items()
                   for fee,t in dist.items()if u+v>=k+target+fee)
    coarse = count({0:row['factor']})
    fine = count(costs)
    if b==91:
        # Recompute the same terminal-price convolution under each weaker tariff.
        def compare(chart):
            bank['413'] = 2,chart
            quote.cache_clear()
            before = len(ledger['receipts'])
            total = count(costs)
            del ledger['receipts'][before:]
            return total
        free_price,ban_price = compare(values),compare(allowed)
        check(fine<=ban_price<=free_price,'correction increased mass')
        ledger['91'].append((arm,free_price,ban_price,fine))
    check(fine<=coarse,'menu relaxation increased mass')
    return coarse,fine


def main(data,out):
    old = prior()
    headings = {'91':'arm plain banned conditional',
                'bonus':'arm axis side conflicts extra checks',
                'arms':'box arm pooled priced selected',
                'losses':'box arm losses forced cover choices',
                'charts':'box arm axes cap bins volume',
                'fees':'box slot choice ways own palette extra',
                'domains':'box arm target removed checks min_fee max_credit minor_net volumes minors fees',
                'receipts':'box arm primary slack count tariff'}
    ledger = {k:[]for k in headings}
    ledger['out'] = out
    estimates = {}
    for b,drops,jobs,folder in cases(out):
        trials = {'direct':measured(data,folder,b,drops,jobs,ledger)}
        if b==91:
            trials['exchange'] = measured(data,out/'exchange',b,exchanged(drops),jobs,ledger,SWAPS)
        selected = min(trials,key=lambda t:trials[t][1])
        estimates[b] = trials[selected]
        ledger['arms'].extend((b,k,*v,int(k==selected))for k,v in trials.items())
        print(b,*('%.6g'%v for v in (old[b],*estimates[b])),flush=True)
    for k,fields in headings.items():
        table(out/f'd2-{k}.tsv',fields,ledger[k])
    estimates[107] = 0,zero.verify(data,out)
    check(estimates.keys()==old.keys(),'incomplete fresh panel')
    result = []
    for b,v in sorted(old.items()):
        coarse,new = estimates.get(b,(v,v))
        result.append((b,int(b in estimates),v,coarse,new,min(v,new)))
    result.append(('all',*(sum(r[k]for r in result)for k in range(1,6))))
    table(out/'d2-upper.tsv','box measured A26 pooled A27 best',result)
    print('all',result[-1][-1],result[-1][2]/result[-1][-1],flush=True)


if __name__=='__main__':
    args = list(map(Path,sys.argv[1:]))
    if len(args)==3:
        acquire(*args)
    else:
        main(*args)
