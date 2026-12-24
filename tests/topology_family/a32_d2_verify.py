"""Recompute all A32 d2 decisions by enumerating disjoint charge thresholds."""
from collections import Counter, defaultdict
from pathlib import Path
import json
import sys

from a23_joint_mixed import check
from a24_d2_verify import packed
from a27_joint_profile import domain
from a29_d2_verify import A27, PUB, prices, records, rows
from a30_d2_verify import options
from a31_d2_verify import started

A31 = PUB/'A31-B31'


def prior(data,b,read):
    if b in (3,5):
        current,weights = started(data,b,read)
        for r in rows(A31,'quotes',b):
            key = tuple(int(r[q]) for q in ('fee','group','primary','slack'))
            check(weights[key]==int(r['ways']) and current[key]==int(r['incumbent']),
                  'changed A31 receipt')
            current[key] = int(r['selected'])
        return current,weights

    # Convolve the full named slot menus directly. Use the same fee
    # table for all assignments, even when the new price is unavailable.
    parent,_,axes,_,small = domain(data,b)
    check([a['remove'] for a in axes[:4]]==[[23],[121],[274,469],[574]],
          'changed secondary price sites')
    fees = {(int(r['slot']),int(r['choice'])):int(r['extra']) for r in rows(A27,'fees',b)}
    path = data/f'larch3-A27-B27.vrbzyRru/d2/choices/{b}.json'
    dist = Counter({0:1})
    for j,menu in enumerate(json.loads(path.read_text())):
        added = Counter()
        for f,v in dist.items():
            for k,(_,_,ways) in enumerate(menu):
                added[f+fees.get((j,k),0)] += v*ways
        dist = added
    check(sum(dist.values())==parent['factor'],'changed secondary factor')
    volume,bank = read(-1)
    price = prices(bank)
    weights = Counter()
    current = {}
    for (v,k),w in small.items():
        for f,t in dist.items():
            need = parent['target']+k+f-v
            for u,base in volume.items():
                if u>=need:
                    key = f,-1,u,u-need
                    weights[key] += w*t
                    current[key] = price(u,u-need,base)
    return current,weights


def verify(data,out,b,baseline):
    read = options(data,b)
    current,weights = prior(data,b,read)
    def total():
        return sum(w*current[k] for k,w in weights.items())
    check(total()==baseline,'old upper')
    quotes = defaultdict(dict)
    for r in rows(out,'quotes',b):
        key = tuple(int(r[q]) for q in ('fee','group','primary','slack'))
        index = int(r['step'])
        check(key not in quotes[index],'duplicate receipt')
        quotes[index][key] = r
    four = defaultdict(list)
    for r in rows(out,'four',b):
        four[int(r['step'])].append(r)
    allowed = defaultdict(list)
    for action in rows(out,'actions',b):
        before = total()
        step = int(action['step'])
        name,kind = action['action'],action['kind']
        box,arm,h = name.split('-')
        h = int(h)
        check(b==int(box) and int(action['budget'])==h,'action domain')
        ledger = quotes.pop(step,{})
        if kind=='memory':
            check(not ledger and before==int(action['after'])==int(action['before'])==
                  int(action['proposed']) and not int(action['gain']),'charged failed test')
            continue
        counts = Counter()
        if kind=='four':
            relaxed = arm in ('release','block')
            cohort = (2 if b==3 else -1) if relaxed else 0
            code = 'h' if cohort<0 else str(cohort)
            old = data/f'larch3-A29-B29.mhdFDpuN/d2/charts/{b}-{code}-0.json'
            basis = {k:v for k,v in packed(old).items() if k[0]<32}
            measured = Counter()
            for (u,z,i,j,t),v in packed(out/f'charts/{name}.json').items():
                measured[u,i,j,z] += v
            check(not measured-Counter(basis),'four marks outside basis')
            records4 = four.pop(step)
            for r in records4:
                sample = tuple(int(r[q]) for q in ('primary','score121','score23','score574'))
                start = basis.pop(sample)
                incumbent = min([start]+[chart[sample] for chart in allowed[cohort]])
                selected = min(incumbent,measured[sample])
                check(r['cohort']==code and int(r['triple'])==start and
                      int(r['incumbent'])==incumbent and int(r['proposed'])==measured[sample]
                      and int(r['selected'])==selected,'four-mark overlap')
                counts[sample[0]] += selected
            check(not basis,'missed basis')
            allowed[cohort].append(measured)
        elif b in (3,5):
            floor = (14 if b==3 else 9 if arm=='0' else 10)+h
            key = '123' if b==3 else '125'
        else:
            floor = b-41+(h if h>1 else 0)
            key = '12' if arm in ('base','pair') else '124'
        if kind!='four':
            for (u,i,j,t),ways in packed(out/f'charts/{name}.json').items():
                due = max(0,i-2)+max(0,j-2)+max(0,t-2)
                check(due<=h and ways>0,'unpriced resolution')
                counts[u,due] += ways
        price = {}
        trial = 0
        for cell,w in weights.items():
            f,g,u,s = cell
            if kind=='four':
                selected = s==0 and (g==-1 if cohort<0 else g in (cohort,cohort+1))
            else:
                selected = u>=floor and (b>5 or arm==('h' if g<0 else str(g//2*2)))
            if not selected:
                trial += current[cell]*w
                continue
            if kind=='four':
                value = counts[u]
            else:
                volume,bank = read(g)
                if g not in price:
                    price[g] = prices({**bank,key:(h,counts)})
                value = price[g](u,s,volume[u])
            r = ledger.pop(cell)
            check(int(r['ways'])==w and int(r['incumbent'])==current[cell] and
                  int(r['proposed'])==value,'changed cell')
            trial += value*w
            current[cell] = min(value,current[cell])
            check(current[cell]==int(r['selected']),'lost tighter cell')
        check(not ledger and int(action['before'])==before and int(action['after'])==total() and
              int(action['proposed'])==trial and int(action['gain'])==before-total(),'parent action')
    check(not quotes and not four,'unused receipt')
    cells = Counter()
    for (f,g,u,s),w in weights.items():
        cells[f,s] += current[f,g,u,s]*w
    for r in rows(out,'residual',b):
        check(cells.pop((int(r['fee']),int(r['slack'])))==int(r['weight']),'old residual')
    check(not +cells,'missing residual')
    return total()


def main(data,out):
    old = list(records(A31/'d2-upper.tsv'))
    prior = {int(r['box']):int(r['best']) for r in old[:-1]}
    fresh = list(records(out/'d2-upper.tsv'))
    check(len(old)==len(fresh)==98 and len(prior)==97,'changed partition')
    result = 0
    for r in fresh[:-1]:
        b = int(r['box'])
        base = prior.pop(b)
        value = verify(data,out,b,base) if b in (3,5,52,53) else base
        check(base==int(r['A31']) and value==int(r['best'])==int(r['A32'])<=base,
              'changed parent upper')
        result += value
    row = fresh[-1]
    check(not prior and row['box']=='all' and row['A31']==old[-1]['best'] and
          result==int(row['best'])==int(row['A32']),'incorrect total')
    print('d2 verified',result,flush=True)


if __name__=='__main__':
    main(*map(Path,sys.argv[1:]))
