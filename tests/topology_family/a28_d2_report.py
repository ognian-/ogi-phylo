"""Reweight A27 d2 receipts on disjoint terminal and minor-net classes."""
from collections import Counter, defaultdict
from functools import cache, reduce
from pathlib import Path
import sys

from a18_d2 import trees
from a23_joint_prices import free
from a23_joint_report import best
from a26_joint_response import price
from a27_joint_report import measured
from a28_d2 import PUB, Panel, check, packed, records, pair_jobs, table, bans
from a28_d2_exchange import patterns, query


def prior():
    rows = list(records(PUB/'A27-B27/d2-upper.tsv'))
    old = {int(r['box']):int(r['best']) for r in rows[:-1]}
    check(len(old)==97 and sum(old.values())==int(rows[-1]['best']),'A27 assembly')
    return old


def read_original(panel,old):
    b = panel.b
    ledger = defaultdict(list,out=panel.old)
    _,value = measured(panel.data,panel.folder,b,panel.drops,panel.jobs,ledger,panel.swaps)
    check(old==value,'changed A27 baseline')
    quotes = {(u,s):v for _,_,u,s,v,_ in ledger['receipts']}
    raw = packed(panel.folder/f'{b}-00-0.json')
    volume = {u:w for (u,i,j,p),w in raw.items()}
    bank = {}
    for key,h in panel.jobs.items():
        counts = Counter()
        for (u,i,j,p),w in packed(panel.folder/f'{b}-{key}-{h}.json').items():
            counts[u,p] += w
        bank[key] = h,counts
    return quotes,volume,bank


def scan_pairs(panel,ledger):
    b = panel.b
    banks,volumes = defaultdict(dict),{}
    unfiltered = {}
    seen = {}
    for name,raw,earned,marks,tags in pair_jobs(panel):
        source = seen.setdefault((raw,earned),name)
        hist = packed(panel.out/f'charts/{source}.json')
        if tags:
            old = Counter()
            lost = {k:Counter() for k,obs,keep in panel.plans.values()}
            for (c,i,j,p),v in hist.items():
                flags,u = divmod(c,32)
                check(flags < 1<<len(tags),'bad terminal flags')
                old[u,i,j,p] += v
                credited = (j if b==5 else i)==1
                check(not flags or credited,'spurious terminal display')
                for k,obs,keep in panel.plans.values():
                    permitted = any(flags>>tags.index(x)&1 for x in keep[121])
                    lost[k][u,p+int(credited and not permitted)] += v
            check(old==packed(panel.folder/f'{b}-12-{panel.jobs["12"]}.json'),
                  'erasing the terminal flags changed the old chart')
            continue
        _,group,key = name.split('-')
        g = int(group)
        ledger['charts'].append((b,g,key,source,len(hist),sum(hist.values())))
        if key=='00':
            check(all(i==j==p==0 for u,i,j,p in hist) and sum(hist.values())==trees(panel.n),
                  'wrong scalar population')
            volumes[g] = Counter({u:v for (u,i,j,p),v in hist.items()})
            continue
        if key=='ban':
            untagged = Counter()
            allowed = Counter()
            for (c,i,j,p),v in hist.items():
                flags,u = divmod(c,32)
                check(flags<=5,'unexpected ban')
                untagged[u,i,j,p] += v
                if not flags:
                    allowed[u,p] += v
            check(untagged==unfiltered.pop(g),'erasing bans changed pair chart')
            banks[g][key] = panel.jobs['12'],allowed
            continue
        if key=='12':
            check(g not in unfiltered, "repeated unfiltered pair chart")
            unfiltered[g] = hist
        h = panel.jobs[key]
        a,d = weights = tuple(len(m['remove']) for m in marks)
        expected = free(panel.n,[m['mark'][1:] for m in marks],weights,2+h//a,2+h//d,h,True)
        values,margin = Counter(),Counter()
        for (u,i,j,p),v in hist.items():
            margin[i,j,p] += v
            values[u,p] += v
        check(margin==expected,'wrong unconditional pair margin')
        banks[g][key] = h,values
    check(not unfiltered, "missing ban chart")
    return banks,volumes,lost


def extra(i,j,t,trigger):
    p = price('124',(i,j,t))
    if not trigger:
        p += max((k for q,k in zip((i,j,t),(2,1,2)) if q==1),default=0)
    return p


def scan_exchange(panel,ledger):
    old = packed(panel.folder/'91-ban413-2.json')
    erasure = Counter()
    for (c,i,j,t),v in packed(panel.out/'charts/91-control.json').items():
        check(c<192,'control overflow')
        q = c%96
        erasure[q%16+32*(q//16),i,j,t] += v
    check(erasure==old,'91 full tagged chart changed')
    baseline = Counter({key:v for key,v in old.items() if key[0]<64})
    tagged = Counter()
    banks = {g:[Counter() for k in range(3)] for g,_,_ in panel.plans.values()}
    _,_,ledger['orientations'] = patterns(panel)
    def fmt(items):
        return ','.join(map(hex,items)) or '-'
    for name,raw,(yes,no,z,values) in query(panel):
        hist = packed(panel.out/f'charts/{name}.json')
        for side,flags in enumerate(values):
            tally = 0
            digit = len(yes)+(len(yes)+1)*side
            for (c,i,j,t),v in hist.items():
                if c//32!=digit:
                    continue
                tally += v
                u,trigger = c%16,c//16%2
                tagged[u+trigger*32,i,j,t] += v
                p = extra(i,j,t,trigger)
                for g,(x,y) in enumerate(flags):
                    for k,loss in enumerate((x,y,x+y)):
                        banks[g][k][u,p+loss] += v
            ledger['leaves'].append((name,side,fmt(yes),fmt(no),hex(z),
                                     ','.join(f'{x}{y}' for x,y in flags),tally))
    check(tagged==baseline,'partition erasure failed on the named unbanned chart')
    return banks


def receipts(panel,vol,bank,group,arm,ledger):
    for key,(h,v) in bank.items():
        check(all(sum(v[c,l] for l in range(h+1))<=vol.get(c,0) for c,p in v),
              'conditional volume exceeded')
    @cache
    def quote(u,s):
        charts = {k:[raw[u,p] for p in range(h+1)] for k,(h,raw) in bank.items()}
        value,receipt = best(charts,s,vol[u])
        ledger['receipts'].append((panel.b,group,arm,u,s,value,receipt))
        return value
    return lambda need: sum(quote(u,u-need) for u in vol if u>=need)


def calculate(panel,old,ledger):
    b = panel.b
    quotes,volume,bank = read_original(panel,old)
    ledger['vectors'].extend(panel.ledger)
    ledger['bans'].extend((b,hex(x),hex(y)) for x,y in bans(panel))
    ledger['panels'].append(panel.stats)
    target = panel.row['target']
    def previous(need):
        return sum(quotes[u,u-need] for u in volume if u>=need)
    hist = Counter()
    for (v,k),w in panel.small.items():
        hist[v-k] += w
    low = min(panel.costs)
    untouched = 0
    for fee,ways in sorted(panel.costs.items()):
        total = ways*sum(previous(target+fee-net)*w for net,w in hist.items())
        if fee>low:
            untouched += total
        ledger['fees'].append((b,fee,ways,total))
    if b==91:
        banks = scan_exchange(panel,ledger)
    else:
        banks,volumes,tagged = scan_pairs(panel,ledger)
    groups = Counter()
    for g,v in panel.choices:
        groups[g] += v
    # Counterfactual with the minimum fee known but slot masks pooled again.
    # Here that mask union is realized by an existing response group.
    selected = {5:(121,337),3:(52,121,418,518,661),91:(424,427)}[b]
    union = {s:[reduce(int.__or__,column) for column in zip(*(obs[s] for i,obs,w in panel.tuples))]
             for s in selected}
    pooled_group, = [g for g,obs,keep in panel.plans.values() if all(obs[s]==union[s] for s in union)]
    pooled = untouched
    totals = [untouched]*5
    for g,ways in sorted(groups.items()):
        if b==91:
            offers = [receipts(panel,volume,dict(bank,**{'413':(2,x)}),g,arm,ledger)
                      for x,arm in zip(banks[g],('424','427','joint'))]
        else:
            tag = receipts(panel,volume,dict(bank,**{'12':(panel.jobs['12'],tagged[g])}),g,
                           'tagged',ledger)
            restricted = banks[g].pop('ban')
            fresh = receipts(panel,volumes[g],banks[g],g,'refined',ledger)
            priced = receipts(panel,volumes[g],{**banks[g],'12':restricted},g,'banned',ledger)
            offers = [tag,fresh,priced]
        for net,w in sorted(hist.items()):
            need = target+low-net
            if need>max(volume):
                continue
            values = [previous(need),*(fn(need) for fn in offers)]
            values.append(min(values))
            if g==pooled_group:
                pooled += panel.costs[low]*w*values[-1]
            ledger['units'].append((b,g,ways,net,w,need,*values))
            for i,v in enumerate(values):
                totals[i] += ways*w*v
    check(totals[0]==old,'changed prior receipt')
    # Rank the actual remaining minimum-fee contributions. Each unit chose
    # the last test. If that changes, use the winning arm's own credit basis.
    cells = Counter()
    for box,group,ways,net,w,need,prior,first,second,joint,chosen in ledger['units']:
        if box!=b:
            continue
        check(joint==chosen,'unreported winning arm')
        for q,j,arm,u,s,count,tariff in ledger['receipts']:
            if (q,j,arm,u-s)==(b,group,'joint' if b==91 else 'banned',need):
                cells[u,s,tariff] += count*ways*w
    check(sum(cells.values())+untouched==totals[-1],'unmatched cell weights')
    ledger['priorities'].extend((b,*q,v) for q,v in cells.most_common() if v)
    ledger['pooling'].append((b,pooled_group,pooled,totals[-1],pooled-totals[-1]))
    ledger['ablation'].append((b,untouched,*totals))
    print(b,'prior, single tests, combined, selected',*[f'{x:.7e}' for x in totals],flush=True)
    return totals[-1]


def main(data,out,boxes):
    old = prior()
    new = dict(old)
    ledger = defaultdict(list)
    for b in boxes:
        new[b] = calculate(Panel(data,out,b),old[b],ledger)
    headings = {
        'panels':'box fee terminal_tuples full_vectors grants charts joint ways grant_sites chart_sites extra varying',
        'vectors':'box vector group ways masks reduced_candidates',
        'bans':'box named primary',
        'charts':'box group axes source bins volume',
        'orientations':'grant receiver trigger color distal inside outside required',
        'leaves':'query side required excluded test lost_pairs volume',
        'receipts':'box group arm primary slack count tariff',
        'units':'box group ways net minor need A27 first second joint selected',
        'priorities':'box primary slack tariff weight',
        'pooling':'box group pooled observed difference',
        'ablation':'box higher_fees A27 first second joint best',
        'fees':'box fee ways A27',
        'upper':'box A27 A28 best'}
    upper = [(b,v,new[b],min(v,new[b])) for b,v in sorted(old.items())]
    upper.append(('all',*(sum(row[k] for row in upper) for k in (1,2,3))))
    ledger['upper'] = upper
    for key,fields in headings.items():
        table(out/f'd2-{key}.tsv',fields,ledger[key])
    print('all',*upper[-1][1:],flush=True)


if __name__=='__main__':
    data,out = map(Path,sys.argv[1:3])
    main(data,out,[5,3,91])
