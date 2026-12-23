"""Reassemble the 97-box d2 ceiling with simultaneous blockers and response tariffs."""
from collections import Counter
from functools import cache
from pathlib import Path
import sys

from a15_d2_report import table
from a18_d2 import trees
from a23_joint_prices import free
from a23_joint_report import best
from a24_d2_verify import packed
from a24_joint_report import PUB, records
from a25_joint_minor import secondary
from a26_joint_blockers import verify
from a26_joint_profile import assignments, check, source, request
from a26_joint_response import load, price, project, shift

A24 = 'larch3-A24-B24.zSsgzIxi/joint'
A25 = 'larch3-A25-B25.utnRMJaI/d2'
PREV = PUB/'A25-B25'
MENU = {
    # (price groups, weighted excess cap, number of joint exchanges)
    107: [('00',0,2),('12',4,1),('15',3,1),('24',3,1),('124',1,2),('124',2,1)],
    91: [('00',0,1),('14',1,1),('23',4,1)],
    3: [('00',0,0),('12',1,0),('34',2,0),('67',1,0),('89',1,0)]
}


def cases():
    for prefix in ('','a-'):
        for b in MENU:
            for axes,h,depth in MENU[b]:
                for k in range((1,2,8)[depth]):
                    yield f'{prefix}{b}-{axes}-{h}-{k}'


def previous():
    rows = list(records(PREV/'d2-upper.tsv'))
    result = {int(r['box']):int(r['best']) for r in rows if r['box'].isdigit()}
    check(len(result)==97 and 99 in result and sum(result.values())==
          next(int(r['best'])for r in rows if r['box']=='all'), 'A25 assembly changed')
    return result


def margin(t):
    return sum(t.values())


def reduce_flags(raw):
    out = Counter()
    for (c,x,y,r,s,i,j,t),v in raw.items():
        out[c,x,y,r,s] += v
    return out


def check_chart(data,out,b,axes,h,depth,ledger,prefix):
    row, parent, marks = assignments(data,b,axes)
    check(row==source(data,b)[0], 'anchor changed')
    n = len(dict(row['parts'])[parent])
    for k in range((1,2,8)[depth]):
        request(data,f'{prefix}{b}-{axes}-{h}-{k}',6050)
    hist = load(out,b,axes,h,depth,prefix)
    pop = load(out,b,'00',0,depth,prefix)
    check(not reduce_flags(hist)-reduce_flags(pop),'cost chart exceeds volume')
    obs = Counter()
    for (*_,i,j,t),v in hist.items():
        obs[i,j,t] += v
    if axes=='00':
        check(obs==Counter({(0,0,0):trees(n)}),'scalar resolution count')
    elif axes=='124':
        check([len(m['remove'])for m in marks]==[1,1,4],'different triple weights')
        ref = Counter()
        for (c,i,j,t),v in packed(data/A24/f'{b}-124-{h}.json').items():
            ref[i,j,t] += v
        check(ref==Counter({q:v*row['factor'] for q,v in obs.items()}),'triple volume')
        if h==2:
            check(shift(hist,axes,1)==load(out,b,axes,1,1,prefix),'incorrect triple overlap')
            sub = Counter()
            for (*q,i,j,t),v in hist.items():
                sub[*q,min(i,2),min(j,2),price(axes,(i,j,t))] += v
            check(not sub-load(out,b,'12',4,1,prefix),'triple exceeds pair')
    else:
        a,d = [len(m['remove']) for m in marks]
        expected = free(n,[m['mark'][1:]for m in marks],(a,d),2+h//a,2+h//d,h,True)
        check(obs==expected,'wrong pair volume')
    ledger['charts'].append((b,int(bool(prefix)),axes,h,depth,len(hist),margin(obs)))
    return {i:mark['remove']for i,mark in zip(axes,marks)}


def tariff(data,out,b,ledger,extended):
    prefix = 'a-' if extended else ''
    row, _ = source(data,b)
    used,_,_,_,fine = secondary(data,b,data/A25)
    marks = {}
    for axes,h,depth in MENU[b]:
        signed = check_chart(data,out,b,axes,h,depth,ledger,prefix)
        for k,sites in signed.items():
            check(marks.setdefault(k,sites)==sites,'tariff axes have different charges')
    sites = [s for q in marks.values() for s in q]
    check(len(set(sites))==len(sites) and not set(sites)&used,'overlapping sites')
    # The second set of deletions uses a separate pool of original
    # grant columns. Check both proofs when assembling the extended arm.
    if extended:
        verify(data,b,set(sites),used,{'triggers':[],'debits':[]})
    bonus = {} if b==107 else None
    n = verify(data,b,set(sites),used,ledger,extended,bonus if extended else None)
    if b==107:
        if not extended:
            verify(data,b,set(sites),used,{'triggers':[],'debits':[]},True,bonus,True)
        ledger['conditional'].extend((int(extended),int(i),int(j),v)
                                     for (i,j),v in sorted(bonus.items()))
    print(b,'compatible trigger sets',n,flush=True)
    target,factor = row['target'],row['factor']
    if b==107:
        check(fine==Counter({(0,0):1}) and target==12,'changed credit threshold')
    # One exchange on every chart (none on 3). The other replacements
    # are credited for Y alone, a valid relaxation of X AND Y.
    depth = min(1,MENU[b][0][2])
    bank = {}
    for axes,h,_ in MENU[b]:
        bins = Counter()
        for (c,i,j,t),v in project(load(out,b,axes,h,depth,prefix),'AA').items():
            bins[c,price(axes,(i,j,t))] += v
        bank[axes] = h,bins
    _,volume = bank.pop('00')
    if b==107:
        # Keep the SAME primary-credit partition U for every tariff.
        # On the triple charge one extra unit for (R,S)=(0,1).
        # H=1 contains every cell of corrected price <=1. For a higher
        # tariff, the H=2 chart may still use the weaker old price.
        split = Counter()
        conditioned = {'12':Counter(),'124':Counter()}
        # The two charts share both groups. A disjoint tariff cannot
        # charge their conditional bonus twice. On the triple recover
        # the lost 424 credit at p<=1 and give it back at p=2.
        for axes,h in [('12',4),('124',2)]:
            for (u,i,j,t),v in project(load(out,b,axes,h,1,prefix),'A').items():
                p = price(axes,(i,j,t))
                if axes=='12' or p==2:
                    conditioned[axes][u,p+bonus[i==1,j==1]] += v
        for (c,x,y,r,s,i,j,t),v in load(out,b,'124',1,2,prefix).items():
            p = price('124',(i,j,t))
            u = c+x*y+s
            split[u,p+(1-r)*s] += v
            conditioned['124'][u,p+(1-r)*s+bonus[i==1,j==1]] += v
        check(all(sum(split[u,p]for p in range(h+1))<=sum(bank['124'][1][u,p]for p in range(h+1))
                  for u,_ in volume for h in (0,1)), 'charge increased cumulative count')
    @cache
    def quote(u,s):
        tables = {k:[raw[u,p]for p in range(h+1)]for k,(h,raw)in bank.items()}
        before,old = best(tables,s,volume[u,0])
        value,receipt = before,old
        if b==107:
            tables['124'] = [split[u,p] for p in (0,1)]
            fresh,cert = best(tables,s,volume[u,0])
            if fresh<before:
                value,receipt = fresh,'corrected-'+cert
        final,fee = value,receipt
        if b==107:
            for axes,bins in conditioned.items():
                tables[axes] = [bins[u,p]for p in range(bank[axes][0]+1)]
            final,fee = best(tables,s,volume[u,0])
            check(final<=value,'conditional charge increased price')
        ledger['receipts'].append((b,int(extended),u,s,before,old,value,receipt,final,fee))
        return before,value,final
    sums = {}
    for u,_ in sorted(volume):
        for (v,k),w in sorted(fine.items()):
            slack = u+v-k-target
            if slack<0:
                continue
            before,after,final = quote(u,slack)
            totals = sums.setdefault(u+v,[0,0,0])
            totals[0] += before*factor*w
            totals[1] += after*factor*w
            totals[2] += final*factor*w
    ledger['slices'].extend((b,int(extended),c,*vals)for c,vals in sorted(sums.items()))
    return tuple(map(sum,zip(*sums.values()))),bonus


def diagnostic(data,out,prefix,bonus):
    """Compare the old 12..15 prefix alone. Do not add it to the new partition."""
    row,_ = source(data,107)
    factor = row['factor']
    # Under the old prefix p4=0. Up to two replacement-only grants
    # can increase AA above old credit, three for AY.
    cells = Counter()
    conditioned = Counter()
    modes = []
    for mode in ('XX','YY','AY','YA','AA'):
        values = project(load(out,107,'124',1,2,prefix),mode)
        for p in (0,1):
            upper = 15+2+mode.count('Y')
            cost = 0
            for (c,i,j,t),v in values.items():
                if price('124',(i,j,t))==p and 12+p<=c<=upper:
                    cost += v*factor
                    if mode=='AA':
                        cells[p,min(2,i),min(2,j)] += v*factor
                        if c>=12+p+bonus[i==1,j==1]:
                            conditioned[p,min(2,i),min(2,j)] += v*factor
            modes.append((mode,p,upper,cost))
    for p,axes,h in [(2,'124',2),(3,'12',4)]:
        for (c,i,j,t),v in project(load(out,107,axes,h,1,prefix),'A').items():
            if price(axes,(i,j,t))==p and 12+p<=c<=18:
                cells[p,min(2,i),min(2,j)] += v*factor
                if c>=12+p+bonus[i==1,j==1]:
                    conditioned[p,min(2,i),min(2,j)] += v*factor
    comparison = []
    for r in records(PREV/'d2-prefix.tsv'):
        p,i,j,old = (int(r[k])for k in ('price','i','j','upper'))
        v = cells.pop((p,i,j),0)
        q = conditioned[p,i,j]
        comparison.append((p,i,j,old,v,q,min(q,old)))
    check(not cells and len(comparison)==13,'prefix does not align')
    table(out/f'd2-{prefix}prefix.tsv','price i j A25 shifted conditional best',comparison)
    table(out/f'd2-{prefix}exchanges.tsv','mode price upper_credit shifted',modes)


def main(data,out):
    original = previous()
    headings = {'receipts':'box extended primary slack before old corrected tariff conditional fee',
                'conditional':'extended first_one second_one extra',
                'charts':'box extended axes cap depth rows volume',
                'slices':'box extended revised_credit before corrected conditional',
                'triggers':'box pool site side substitute receivers conflicts',
                'debits':'box pool grants paths mandatory cover assignments'}
    ledger = {k:[]for k in headings}
    estimates = {}
    for b in MENU:
        base,bonus = tariff(data,out,b,ledger,False)
        active,extra = tariff(data,out,b,ledger,True)
        if b==107:
            diagnostic(data,out,'',bonus)
            diagnostic(data,out,'a-',extra)
        estimates[b] = (*base,*active)
        print(b,*('%.6g'%v for v in [original[b],*estimates[b]]),flush=True)
    for k,fields in headings.items():
        table(out/f'd2-{k}.tsv',fields,ledger[k])
    rows = []
    for b,v in sorted(original.items()):
        costs = estimates.get(b,(v,)*6)
        value = min(costs[2],costs[5])
        rows.append((b,v,*costs,value,min(v,value)))
    rows.append(('all',*(sum(r[k]for r in rows)for k in range(1,10))))
    table(out/'d2-upper.tsv','box A25 before corrected conditional active_before active_corrected active_conditional A26 best',rows)
    print('all',rows[-1][-1],rows[-1][1]/rows[-1][-1],flush=True)


if __name__=='__main__':
    main(*map(Path,sys.argv[1:]))
