"""Reconcile the A32 credit tails, retaining A31's whole-cell minima."""
from collections import Counter
from functools import cache
from hashlib import sha256
from pathlib import Path
import sys

from a15_d2_report import table
from a24_d2_verify import packed
from a27_joint_menu import fees
from a27_joint_profile import domain
from a29_d2 import panel, score
from a29_d2_report import tariff
from a31_d2_report import prior as previous
from a31_d2_exchange import margin
from a32_d2 import PLAN, PUB, check, records, problem

OLD = PUB/'A31-B31'
BOXES = (3,5,52,53)
SECONDARY = (52,53)


def prior(data,out):
    ledger,_ = previous(data,out)
    parent = list(records(OLD/'d2-upper.tsv'))
    old = {int(r['box']):int(r['best']) for r in parent[:-1]}
    check(len(old)==97 and sum(old.values())==int(parent[-1]['best']),'A31 partition')
    for r in records(OLD/'d2-quotes.tsv'):
        b = int(r['box'])
        key = tuple(int(r[q]) for q in ('fee','group','primary','slack'))
        check(ledger.current[b][key]==int(r['incumbent']) and
              ledger.weight[b][key]==int(r['ways']),'broken A31 chain')
        ledger.current[b][key] = int(r['selected'])
    for b in SECONDARY:
        row,_,_,_,minor = domain(data,b)
        dist = fees(data,data/'larch3-A27-B27.vrbzyRru/d2',b,[])
        volume,_ = boost(data,b)
        prior = {(int(r['primary']),int(r['slack'])):int(r['count'])
                 for r in records(PUB/'A27-B27/d2-receipts.tsv') if int(r['box'])==b}
        weights = Counter()
        for u in volume:
            for (v,k),w in minor.items():
                for f,t in dist.items():
                    s = u+v-k-row['target']-f
                    if s>=0:
                        weights[f,-1,u,s] += t*w
        for key,w in weights.items():
            ledger.current[b][key] = prior[key[2:]]
            ledger.weight[b][key] = w
    for b in ledger.current:
        check(ledger.total(b)==old[b],'incomplete A31 ledger')
    return ledger,old


@cache
def boost(data,b):
    folder = data/'larch3-A27-B27.vrbzyRru/d2/boost'
    volume = {u:w for (u,i,j,t),w in packed(folder/f'{b}-00-0.json').items()}
    bank = {}
    for pair in ('12','34'):
        hist = Counter()
        for (u,i,j,t),v in packed(folder/f'{b}-{pair}-2.json').items():
            hist[u,t] += v
        bank[pair] = 2,hist
    check(max(volume)<32,'credit radix')
    return volume,bank


def checked(ledger,r,bonus):
    data,out = ledger.data,ledger.out
    name = r['query']
    box,arm,h = name.split('-')
    b,h = int(box),int(h)
    hist = packed(out/f'charts/{name}.json')
    free = packed(out/f'charts/{name}-free.json')
    margin(hist,free)
    price,observed = Counter(),Counter()
    minimum = int(r['floor'])+sum(bonus)
    paired = arm in ('base','pair')
    for (u,i,j,t),v in hist.items():
        check(score((i,j,t))<=h and u<32 and min(i,j)>=1 and (t==0)==paired,'invalid score')
        raw = u-sum(w for x,w in zip((i,j,t),bonus) if x==1)
        if b in SECONDARY:
            check(raw>=int(r['floor']),'wrong secondary floor')
        else:
            check(u>=minimum,'wrong primary floor')
        price[u,score((i,j,t))] += v
        x,y = (i,j) if b==3 else (j,i)
        observed[u,min(x,2),min(y,2),score((x,y))] += v
    ledger.log['margins'].append((name,minimum,len(hist),sum(hist.values()),sum(free.values())))
    if b in SECONDARY:
        old = packed(data/f'larch3-A27-B27.vrbzyRru/d2/boost/{b}-12-2.json')
        allowed = Counter({k:v for k,v in old.items()
                           if k[0]>=int(r['floor'])+int(k[1]==1) and k[3]<=min(h,2)})
        projected = Counter({k:v for k,v in observed.items() if k[3]<=2})
        check(not projected-allowed and (arm!='base' or projected==allowed),
              'A27 secondary pair margin')
        earlier = {'pair':'base','loose':'pair','exact':'loose'}.get(arm)
        if h>1:
            check(arm in ('exact','wide'),'unsupported secondary extension')
            for values,suffix in ((hist,''),(free,'-free')):
                prior = packed(out/f'charts/{box}-exact-{h-1}{suffix}.json')
                check({k:v for k,v in values.items() if score(k[1:])<h}==
                      {k:v for k,v in prior.items() if suffix or
                       k[0]-int(k[2]==1)>=int(r['floor'])},'secondary overlap')
        elif earlier:
            prev = packed(out/f'charts/{box}-{earlier}-{h}.json')
            def cumulative(values):
                costs = Counter()
                for (u,i,j,t),v in values.items():
                    for level in range(score((i,j,t)),h+1):
                        costs[u,i,j,level] += v
                return costs
            check(not cumulative(hist)-cumulative(prev),'secondary projection exceeded')
    else:
        p = panel(data,out,b)
        if arm=='h':
            old = packed(p.folder/f'{b}-12-{p.jobs["12"]}.json')
        else:
            old = packed(data/f'larch3-A28-B28.6yV6R34x/d2/charts/{b}-{arm}-ban.json')
        check(all(v<=old[k] for k,v in observed.items() if k[3]<=p.jobs['12']),
              'primary pair margin')
        base = {'3-h':('A31-B31.hrSfmI5A',3),'5-0':('A30-B30.H0IyfLus',3),
                '5-h':('A30-B30.H0IyfLus',2)}
        root,limit = base[f'{b}-{arm}']
        for values,suffix in ((hist,''),(free,'-free')):
            old = packed(data/f'larch3-{root}/d2/charts/{b}-{arm}-{limit}{suffix}.json')
            check({k:v for k,v in values.items() if score(k[1:])<=limit}==
                  {k:v for k,v in old.items() if suffix or k[0]>=minimum},'old coefficient overlap')
    return minimum,(h,price)


def checked_four(ledger,prior,step,name,b,arm):
    # All four observations are necessary on the same zero-slack
    # resolution. A fifth observation can be checked in a separate
    # reading and intersected conservatively within each old bin.
    relaxed = arm in ('release','block')
    group = ('h' if b==5 else '2') if relaxed else '0'
    key = b,group
    folder = ledger.data/'larch3-A29-B29.mhdFDpuN/d2/charts'
    observed = packed(ledger.out/f'charts/{name}.json')
    free = packed(ledger.out/f'charts/{name}-free.json')
    totals = Counter()
    projections = []
    for hist,suffix in ((observed,''),(free,'-free')):
        old = packed(folder/f'{b}-{group}-0{suffix}.json')
        allowed = Counter({k:v for k,v in old.items() if k[0]<32})
        cells = Counter()
        for (u,t,i,j,q),w in hist.items():
            check(0<=u<32 and 1<=min(t,i,j,q)<=max(t,i,j,q)<=2,
                  'not a zero-slack four-mark response')
            cells[u,i,j,t] += w
            if not suffix:
                totals[0,t,i,j,q] += w
        check(not cells-allowed,'exceeded A29 triple')
        projections.append((allowed,cells))
    check(not totals-free,'invalid four-mark margin')
    ledger.log['margins'].append((name,0,len(observed),sum(observed.values()),sum(free.values())))
    allowed,current = projections[0]
    incumbent = prior.get(key,allowed)
    prices = Counter()
    for k in sorted(allowed):
        v = min(incumbent[k],current[k])
        prices[k[0]] += v
        ledger.log['four'].append((step,b,group,*k,allowed[k],incumbent[k],current[k],v))
    prior[key] = incumbent & current
    return group,prices


def main(data,out,plan=PLAN):
    ledger,old = prior(data,out)
    log = ledger.log
    focus = ((3,1,4),(5,1,4),(5,2,3))
    def mass(b,fee,slack):
        return sum(v*ledger.weight[b][k] for k,v in ledger.current[b].items()
                   if k[0]==fee and k[-1]==slack)
    before_target = [mass(*k) for k in focus]
    intersections = {}
    samples = list(records(out/'d2-cost.tsv'))
    observed = {r['query']:r for r in samples}
    required = [r['query']+s for r in records(plan) for s in
                (('','-free') if r['status']=='ok' else ('',))]
    check(len(observed)==len(samples) and list(observed)==required and
          all(int(r['nanoseconds'])>0 for r in samples),'unaccounted work')
    for step,r in enumerate(records(plan),1):
        name = r['query']
        box,arm,h = name.split('-')
        b,h = int(box),int(h)
        raw,free,bonus,missing = problem(data,out,r)
        check(sha256((raw+free+str(bonus)).encode()).hexdigest()==r['sha256'],'changed input')
        status = observed[name]['status']
        work = int(observed[name]['work'])
        size = int(observed[name]['bytes'])
        check(status==r['status'] and work==int(r['work']) and size==int(r['bytes']),
              'changed native acquisition')
        before = candidate = ledger.total(b)
        if status=='ok':
            control = observed[name+'-free']
            check(control['status']=='ok' and int(control['work'])==int(r['free_work']) and
                  int(control['bytes'])==int(r['free_bytes']),'changed free control')
            work += int(control['work'])
            size = max(size,int(control['bytes']))
            if r['engine']=='four':
                cohort,sums = checked_four(ledger,intersections,step,name,b,arm)
                minimum,kind = 0,'four'
            else:
                minimum,extra = checked(ledger,r,bonus)
                kind = arm if b in SECONDARY else 'credit'
            candidate = 0
            for key,v in ledger.current[b].items():
                f,g,u,s = key
                active = b in SECONDARY or arm==('h' if g<0 else str(g//2*2))
                proposed = v
                if kind=='four':
                    active = s==0 and cohort==('h' if g<0 else str(g//2*2))
                if u>=minimum and active:
                    if kind=='four':
                        proposed,receipt = sums[u],'four'
                    elif b in SECONDARY:
                        volume,bank = boost(data,b)
                        label = '12' if arm in ('base','pair') else '124'
                    else:
                        volume,bank = ledger.bank(b,g)
                        label = '123' if b==3 else '125'
                    if kind!='four':
                        proposed,receipt = tariff(volume,{**bank,label:extra},u,s)
                    ledger.current[b][key] = min(v,proposed)
                    log['quotes'].append((step,b,*key,ledger.weight[b][key],v,proposed,
                                          min(v,proposed),receipt))
                candidate += proposed*ledger.weight[b][key]
        else:
            check(status=='memory' and not (out/f'charts/{name}.json').exists(),
                  'failed solve cannot change a count')
            kind = status
        after = ledger.total(b)
        check(after<=min(before,candidate),'lost incumbent')
        log['actions'].append((step,b,arm,name,h,work,size,before,candidate,after,
                               before-after,kind,','.join(map(str,missing)) or '-'))
        print(step,name,kind,f'{before:.7e}',f'{after:.7e}',flush=True)
    new = dict(old)
    for b in BOXES:
        new[b] = ledger.total(b)
        cells = Counter()
        for (f,g,u,s),v in ledger.current[b].items():
            cells[f,s] += ledger.weight[b][f,g,u,s]*v
        log['residual'].extend((b,f,s,t) for (f,s),t in sorted(cells.items()) if t)
        check(sum(cells.values())==new[b],'residual total')
    for target,before in zip(focus,before_target):
        after = mass(*target)
        b,fee,s = target
        folder = PUB/('A31-B31' if b==3 else 'A30-B30')
        prev, = [int(r['weight']) for r in records(folder/'d2-residual.tsv')
                 if (int(r['box']),int(r['fee']),int(r['slack']))==target]
        check(prev==before and after<=before,'changed priority ledger')
        log['priority'].append((*target,before,after,before-after))
    controls = {r['query']:r for r in records(PUB/'A30-B30/d2-cost.tsv')}
    for name in ('5-0-3','5-h-2'):
        for suffix in ('','-free'):
            k = name+suffix
            current,earlier = observed[k],controls[k]
            saved = data/f'larch3-A30-B30.H0IyfLus/d2/charts/{k}.json'
            check(saved.read_bytes()==(out/f'charts/{k}.json').read_bytes(),
                  'unequal control coefficients')
            log['comparison'].append((k,earlier['work'],current['work'],
                                      earlier['bytes'],current['bytes']))
    upper = [(b,v,new[b],min(v,new[b])) for b,v in sorted(old.items())]
    upper.append(('all',*(sum(row[k] for row in upper) for k in (1,2,3))))
    log['upper'] = upper
    headings = {
        'margins':'query minimum_credit bins measured free',
        'priority':'box fee slack before after gain',
        'comparison':'query A30_work A32_work A30_bytes A32_bytes',
        'four':'step box cohort primary score121 score23 score574 triple incumbent proposed selected',
        'actions':'step box group action budget work bytes before proposed after gain kind released_slots',
        'quotes':'step box fee group primary slack ways incumbent proposed selected tariff',
        'residual':'box fee slack weight',
        'upper':'box A31 A32 best'}
    for key,fields in headings.items():
        table(out/f'd2-{key}.tsv',fields,log[key])
    print('d2 all',*upper[-1][1:],flush=True)


if __name__=='__main__':
    main(*map(Path,sys.argv[1:]))
