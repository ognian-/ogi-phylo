"""Audit projected costs, price the product at each physical credit and assemble d2."""
from collections import Counter
from functools import cache
from pathlib import Path
import sys

from a15_d2_report import table
from a18_d2 import trees
from a23_joint_mixed import check, job
from a23_joint_report import best, read_chart
from a23_joint_prices import free
from a24_d2_verify import one_each, packed
from a24_joint_report import PUB, panel, records
from a25_joint_minor import divide, marginal, secondary
from a25_joint_profile import request, source


A23 = 'larch3-A23-B23.7YViPMG3/joint'
A24 = 'larch3-A24-B24.zSsgzIxi/joint'
PREV = PUB/'A24-B24'
PAIRS = {
    3: '12-0-m 34-2-m 67-1-mx218_1167 67-1-mx661_1171',
    43: '12-2-m 34-2-m 67-2-mx218_1167',
    103: '12-2-r12 34-2-x23_163_274',
    63: '12-2-m 35-2-m',
    18: '12-2-m 34-2-m',
    51: '13-1-mr13 25-2-m',
    59: '12-1-mr12 45-2-m',
    52: '12-2-m 35-1-mx574',
    53: '12-2-m 35-1-mx574',
    126: '12-1-mr12 24-2-m',
    91: '13-2-mr13 14-1-mr14 23-4-m',
    89: '12-1-m 34-2-m',
    45: '12-1-m 34-2-m',
    7: '12-1-mr12 24-2-m',
    90: '12-1-mr12 35-2-m',
    46: '13-1-mr13 24-2-m',
    50: '13-1-mr13 24-2-m',
    26: '13-1-mr13 25-2-m',
    97: '12-4-mr12 34-2-m',
    44: '13-1-mr13 25-2-m',
    42: '13-1-mr13 24-2-m',
    20: '12-1-m 34-2-m',
    19: '13-1-mr13 25-2-m',
    102: '12-1-mr12',
    5: '12-3-m 35-3-m 67-2-mx574_337',
    92: '14-1-mx23_163_274',
    25: '13-1-mr13 24-2-m',
    23: '13-1-mr13 24-2-m',
    17: '13-1-mr13 24-2-m',
    111: '15-3-m 36-2-mx1171',
}


def previous():
    result = panel()
    for r in records(PREV/'d2-joint-upper.tsv'):
        if r['box'].isdigit():
            result[int(r['box'])] = int(r['best'])
        elif r['box'] == 'all':
            check(sum(result.values()) == int(r['best']), 'A24 assembly changed')
    check(len(result) == 97 and 99 in result, 'missing box')
    return result


def inherited():
    limits = {int(r['credit']):int(r['coupled']) for r in records(PREV/'d2-joint-slices.tsv')
              if r['box'] == '3'}
    for r in records(PREV/'d2-joint-tuples.tsv'):
        check(limits[int(r['credit'])] == int(r['before']), 'A24 splice changed')
        limits[int(r['credit'])] = int(r['after'])
    check(sum(limits.values()) == previous()[3], 'A24 contributions changed')
    return limits


@cache
def parameters(data,b,mode):
    return job(data,b,mode)


def charts(data, out, b, small, used, audit):
    row, stages = source(data,b)
    parent = stages[0]['mark'][0]
    n = len(dict(row['parts'])[parent])
    factor = row['factor']
    total = sum(small.values()) * factor * trees(n)
    base = data/A23 if b in (3,5,52,53,111) else data/A24 if b == 91 else out
    raw = packed(base/f'{b}-00-0-m.json')
    check(sum(raw.values()) == total and all(i==j==p==0 for c,i,j,p in raw), 'bad volume')
    volume = Counter({c:v for (c,i,j,p),v in divide(raw,small,factor).items()})
    check(sum(volume.values()) == trees(n), 'primary volume')
    bank, assigned = {}, {}
    for pair in PAIRS[b].split():
        _, _, mode = pair.split('-')
        new, groups = parameters(data,b,mode)
        check(new == row, 'different credit cohort')
        extra = (b,mode) == (3,'mx661_1171')
        path = (out if extra else base)/f'{b}-{pair}.json'
        axes, h, hist, _, count, _ = read_chart(path,new,groups,total,[],True)
        local = axes
        if extra:
            axes = '89'
        for k,j in zip(axes,local):
            item = groups[int(j)-1]
            sites = item['remove']
            check(assigned.setdefault(k,sites) == sites and item['mark'][0] == parent,
                  'different mark identity')
        values = divide(hist,small,factor)
        check(all(sum(values[c,p] for p in range(h+1)) <= volume[c]
                  for c,_ in values), 'price count exceeds volume')
        bank[axes] = h, values
        audit.append((b,path.stem,count,len(values),sum(values.values())))
    sites = [s for q in assigned.values() for s in q]
    check(len(sites) == len(set(sites)) and not used.intersection(sites),'overlapping path')
    if b == 3:
        check(assigned == {'1':[121],'2':[23],'3':[574],'4':[274,469],'6':[218],'7':[1167],'8':[661],'9':[1171]},
              'price groups')
        before = divide(packed(data/A24/'3-124-0-0.json'),small,factor)
        costs = Counter()
        for (c,i,j,t),v in before.items():
            check(1 <= min(i,j,t) <= max(i,j,t) <= 2,'bad zero price')
            costs[c,0] += v
        check(not costs-bank['12'][1], 'triple exceeds pair')
        bank['124'] = 0, costs
        primary = packed(out/'3-347-2-121-0.json')
        _,_,_,labels,marks = request(data,'3-347-2-121-0',6900)
        check([t['remove'] for t in marks] == [assigned[k] for k in '347'], 'bad chain')
        sub, costs, lower = Counter(), Counter(), Counter()
        for (c,i,j,t),v in primary.items():
            p = max(0,i-2)+2*max(0,j-2)+max(0,t-2)
            check(min(i,j,t)>=1 and p<=2, 'invalid triple price')
            costs[c,p] += v
            sub[c,p-max(0,t-2)] += v
            if p<=1:
                lower[c,i,j,t] += v
        check(not sub-bank['34'][1], 'triple exceeds pair 34')
        check(lower == packed(out/'3-347-1-121-0.json'), 'directional overlap')
        restricted = Counter({q:v for q,v in lower.items() if q[3]<=2})
        check(restricted == divide(packed(data/A24/'3-347-1-0.json'),small,factor),
              'A24 directional overlap')
        check(sum(v for (c,i,j,t),v in primary.items() if i==j==t==1) == one_each(n,labels),
              'all-one triple mismatch')
        bank['347'] = 2,costs
        audit.append((b,'3-347-2-121-0',len(primary),len(costs),sum(costs.values())))
    return volume, bank


def estimate(data,out,b,ledger):
    row, _ = source(data,b)
    used, add, detail, coarse, fine = secondary(data,b,out)
    small = marginal(coarse)
    check(small == marginal(fine), 'different small volumes')
    volume, bank = charts(data,out,b,small,used,ledger['charts'])
    @cache
    def quote(u,s,chains):
        if s < 0:
            return 0
        tables = {k:[raw[u,p] for p in range(h+1)] for k,(h,raw) in bank.items()
                  if chains or len(k)==2}
        value, receipt = best(tables,s,volume[u])
        ledger['receipts'].append((b,u,s,int(chains),value,receipt))
        return value
    def compute(hist,chains):
        terms = Counter()
        for u in volume:
            for (v,k),w in hist.items():
                c = u+v
                if c >= row['target']:
                    terms[c] += row['factor']*w*quote(u,c-row['target']-k,chains)
        return terms
    results = [compute({(x,0):t for x,t in small.items()}, False),
               compute(coarse,False),compute(fine,False),compute(fine,True)]
    old = inherited() if b == 3 else None
    final = 0
    for c in sorted(results[0]):
        line = [r[c] for r in results]
        check(line == sorted(line,reverse=True),'non-monotone costs')
        best_value = min(old[c],line[-1]) if old else line[-1]
        final += best_value
        ledger['slices'].append((b,c,old[c] if old else '-',*line,best_value))
    if old:
        check(set(old) >= set(results[0]) and all(not old[c] for c in set(old)-set(results[0])),
              'missing inherited credit')
    fmt = lambda x: ','.join(map(str,x)) or '-'
    for n,selected,shared,indices in detail:
        ledger['paths'].append((b,n,add,fmt(selected),fmt(shared),fmt(indices)))
    return [sum(r.values()) for r in results]+[final]


def band(data, out):
    # At old slack four the fourth mark need not be cheap. Instead of
    # assuming it is, cover this entire band with measured pair prices.
    b = 107
    row, stages = source(data,b)
    check(row['target'] == 12 and len(row['parts']) == 1, 'wrong band')
    _,_,_,labels,marks = request(data,'107-12-4-11-3',8050)
    v = packed(out/'107-12-4-11-3.json')
    scaled = Counter({k:t*row['factor'] for k,t in v.items()})
    overlap = Counter({k:t for k,t in scaled.items() if k[-1] <= 3})
    check(overlap == packed(data/A24/'107-12-3-3.json'), 'replacement band overlap')
    expected = free(len(labels)-1,[m['mark'][1:] for m in marks],(1,1),6,6,4,True)
    obs = Counter()
    for (c,i,j,p),t in v.items():
        check(0 <= c <= len(row['probes']), 'wrong credit')
        obs[i,j,p] += t
    check(obs == expected,'pair volume at four')
    prior = packed(data/A23/'107-12-2-r12.json')
    projected, original = [parameters(data,b,'r12')[1],stages]
    check(all(set(a['mark'][1:])==set(b['mark'][1:]) for a,b in zip(projected[:2],original[:2])),
          'different pair definitions')
    options = []
    for p in range(5):
        old = sum(t for (c,i,j,q),t in prior.items() if q == p and c==16) if p<=2 else None
        # The three shifted grants must still pay at least the same pair price.
        lo = max(13,12+p)
        new = sum(t for (c,i,j,q),t in scaled.items() if p==q and lo <= c <= 19)
        options.append((p,lo,19,old if old is not None else '-',new,
                        min(old,new) if old is not None else new))
    table(out/'d2-band.tsv','price first last direct shifted upper',options)
    before = next(int(r['coupled']) for r in records(PREV/'d2-joint-slices.tsv')
                  if r['box']=='107' and r['credit']=='16')
    prefix = min((int(r['total']),int(r['last_slack'])) for r in
                 records(PREV/'d2-joint-prefix.tsv') if r['box']=='107')
    check(prefix == (previous()[b],3), 'band already absorbed')
    # In the earlier prefix the fourth mark has multiplicity four, so
    # every old slack <= 3 must have zero excess on that mark.
    chain = packed(out/'107-124-1-114-7.json')
    old = packed(data/A24/'107-124-0-7.json')
    first = Counter()
    cells = Counter()
    for (c,i,j,t),v in chain.items():
        p = max(0,i-2)+max(0,j-2)
        check(min(i,j,t)>=1 and p<=1 and t<=2, 'bad shifted chain cell')
        if not p:
            first[c,i,j,t] += row['factor']*v
        if 12+p <= c <= 22:
            cells[p,min(i,2),min(j,2)] += row['factor']*v
    check(first == old, 'bad shifted overlap')
    def unconditioned(raw):
        result = Counter()
        for (c,i,j,t),v in raw.items():
            result[i,j,t] += v
        return result
    expected = packed(data/A24/'107-124-1.json')
    check(unconditioned(expected) == unconditioned(Counter({q:v*row['factor'] for q,v in chain.items()})),
          'shift changed unconditioned scores')
    choices = []
    for r in records(PREV/'d2-joint-bands.tsv'):
        if r['box'] != '107':
            continue
        p,i,j,base = (int(r[k]) for k in ('price','i','j','upper'))
        shift = cells[p,i,j] if p <= 1 else None
        choices.append((p,i,j,base,shift if shift is not None else '-',
                        min(shift,base) if shift is not None else base))
    table(out/'d2-prefix.tsv','price i j A24 shifted upper',choices)
    current = next(int(r['prefix']) for r in records(PREV/'d2-joint-prefix.tsv')
                   if r['box']=='107' and r['last_slack']=='3')
    check(sum(v[3] for v in choices) == current,'incomplete prefix')
    return (previous()[b]-before+min(before,sum(q[-1] for q in options))
            -current+sum(q[-1] for q in choices))


def main(data, out, selected):
    original = previous()
    ledger = {k:[] for k in ('slices','charts','paths','receipts')}
    estimates = {}
    for b in selected:
        vals = estimate(data,out,b,ledger)
        estimates[b] = vals
        print(b,*('%.6g'%v for v in [original[b],*vals]),flush=True)
    value = band(data,out)
    estimates[107] = [original[107]]*4+[value]
    print(107,'%.6g %.6g'%(original[107],value),flush=True)
    rows = []
    for b in sorted(original):
        v = original[b]
        costs = estimates.get(b,[v]*5)
        rows.append((b,v,*costs,min(costs[-1],v)))
    for label,boxes in [('focus',{3,43,107}),('all',set(original))]:
        rows.append((label,*(sum(r[k] for r in rows if r[0] in boxes) for k in range(1,8))))
    table(out/'d2-upper.tsv','box A24 separate mixed scored coupled revised best',rows)
    print('all',rows[-1][-1],rows[-1][1]/rows[-1][-1],flush=True)
    for k,fields in [('slices','box credit A24 separate mixed scored coupled best'),
                     ('charts','box chart cells histogram volume'),
                     ('paths','box size compulsory mixed shared scored'),
                     ('receipts','box primary slack chains upper price')]:
        table(out/f'd2-{k}.tsv',fields,ledger[k])


if __name__ == '__main__':
    main(*map(Path,sys.argv[1:3]),list(map(int,sys.argv[3:])) or list(PAIRS))
