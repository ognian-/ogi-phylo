"""Reprice the named A30 ledger. Only whole covered cells may improve."""
from collections import Counter
from hashlib import sha256
from pathlib import Path
import sys

from a15_d2_report import table
from a24_d2_verify import packed
from a27_joint_menu import fees
from a29_d2 import score
from a29_d2_report import tariff
from a30_d2_report import Ledger, old_values
from a31_d2 import PUB, check, records, problem
from a31_d2_exchange import Exchange, OLD, margin

PLAN = PUB/'A31-B31/d2-plan.tsv'


def prior(data,out):
    ledger = Ledger(data,out,old_values())
    previous = list(records(OLD/'d2-upper.tsv'))
    old = {int(r['box']):int(r['best']) for r in previous[:-1]}
    check(len(old)==97 and sum(old.values())==int(previous[-1]['best']),'A30 partition')
    for r in records(OLD/'d2-quotes.tsv'):
        b = int(r['box'])
        key = tuple(int(r[q]) for q in ('fee','group','primary','slack'))
        check(ledger.current[b][key]==int(r['incumbent']) and
              ledger.weight[b][key]==int(r['ways']),'broken A30 chain')
        ledger.current[b][key] = int(r['selected'])
    dist = fees(data,data/'larch3-A27-B27.vrbzyRru/d2',97,[])
    for r in records(PUB/'A27-B27/d2-receipts.tsv'):
        if r['box']=='97':
            u,s = int(r['primary']),int(r['slack'])
            f = u-s-15
            key = f,-1,u,s
            check(key not in ledger.current[97],'duplicate inherited cell')
            ledger.current[97][key] = int(r['count'])
            ledger.weight[97][key] = dist[f]
    for b in ledger.current:
        check(ledger.total(b)==old[b],'incomplete A30 ledger')
    return ledger,old


def study(ledger,name,bonus,floor):
    data,out = ledger.data,ledger.out
    box,arm,h = name.split('-')
    h = int(h)
    hist = packed(out/f'charts/{name}.json')
    free = packed(out/f'charts/{name}-free.json')
    margin(hist,free)
    price,observed = Counter(),Counter()
    for (u,i,j,t),v in hist.items():
        check(score((i,j,t))<=h and u<32 and min(i,j)>=1,'invalid response')
        raw = u-sum(w for x,w in zip((i,j,t),bonus) if x==1)
        if box=='97':
            check(raw>=14 and (t==0)==(arm in ('base','pair')),'wrong 97 projection')
        else:
            check(u>=floor and t>=1,'wrong 3 response')
        price[u,score((i,j,t))] += v
        observed[u,min(i,2),min(j,2),score((i,j))] += v
    ledger.log['margins'].append((name,floor,len(hist),sum(hist.values()),sum(free.values())))
    if box=='97':
        old = packed(data/'larch3-A27-B27.vrbzyRru/d2/boost/97-12-3.json')
        old = Counter({k:v for k,v in old.items() if k[0]>=14+int(k[2]==1) and k[3]<=h})
        if arm=='base':
            check(observed==old,'A27 97 primary credit overlap')
        else:
            check(not observed-old,'A27 pair margin exceeded')
        earlier = {'pair':'base','loose':'pair','anchor':'loose','exact':'anchor'}.get(arm)
        if earlier:
            prev = packed(out/f'charts/97-{earlier}-{h}.json')
            def cumulative(values):
                costs = Counter()
                for (u,i,j,t),v in values.items():
                    for level in range(score((i,j,t)),h+1):
                        costs[u,j,level] += v
                return costs
            check(not cumulative(hist)-cumulative(prev),'97 projection exceeds previous envelope')
    else:
        for values,suffix in ((hist,''),(free,'-free')):
            old = packed(data/f'larch3-A30-B30.H0IyfLus/d2/charts/3-{arm}-{h-1}{suffix}.json')
            check({k:v for k,v in values.items() if score(k[1:])<h}==
                  {k:v for k,v in old.items() if suffix or k[0]>=floor},'3 overlap with A30')
        group = -1 if arm=='h' else int(arm)
        _,bank = ledger.bank(3,group)
        cap,pair = bank['12']
        summary = Counter()
        for (u,i,j,t),v in observed.items():
            if t<=cap:
                summary[u,t] += v
        check(not summary-pair,'3 old pair margin exceeded')
    return h,price


def main(data,out,plan=PLAN):
    ledger,old = prior(data,out)
    log = ledger.log
    walk = Exchange(data,out,ledger.weight[91],log)
    samples = list(records(out/'d2-cost.tsv'))
    observed = {r['query']:r for r in samples}
    required = [r['query']+s for r in records(plan) for s in
                (('','-free') if r['status']=='ok' else ('',))]
    check(len(observed)==len(samples) and list(observed)==required and
          all(int(r['nanoseconds'])>0 for r in samples),'unaccounted native work')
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
        group = arm[1:] if b==91 else arm
        if status=='ok':
            control = observed[name+'-free']
            check(control['status']=='ok' and int(control['work'])==int(r['free_work']),
                  'changed free control')
            work += int(control['work'])
            size = max(size,int(control['bytes']))
            floor = int(r['floor'])+sum(bonus)
            if b==91:
                sums = walk.observe(arm,h)
                kind = {'A':'leaf','B':'restored','C':'partition','J':'obstruction',
                        'K':'auxiliary','L':'restored','Q':'exterior','R':'auxiliary',
                        'S':'restored','U':'matched','V':'auxiliary','X':'restored',
                        'D':'exterior','E':'auxiliary','F':'restored',
                        'G':'exterior','H':'auxiliary','I':'restored',
                        'M':'union','N':'auxiliary','O':'restored',
                        'P':'union','W':'auxiliary','T':'restored',
                        'p':'direct','q':'released'}[arm[0]]
            else:
                extra = study(ledger,name,bonus,floor)
                kind = 'tail' if b==3 else arm
            candidate = 0
            for key,v in ledger.current[b].items():
                f,g,u,s = key
                if b==91:
                    active = (s==3 if arm[0]=='C' else
                              sums is not None and s<=h and (g>=3)==(arm[0] in 'BLSXFIOTq'))
                else:
                    active = b==97 or arm==('h' if g<0 else str(g//2*2))
                proposed = v
                if u>=floor and active:
                    if b==91:
                        proposed,receipt = sums[g,u,s],'joint-412' if arm[0] in 'pq' else 'joint-413'
                    elif b==97:
                        check(s<=h,'uncovered 97 credit')
                        proposed,receipt = sum(extra[1][u,j] for j in range(s+1)),arm
                    else:
                        volume,bank = ledger.bank(3,g)
                        proposed,receipt = tariff(volume,{**bank,'123':extra},u,s)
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
        log['actions'].append((step,b,group,name,h,work,size,before,candidate,after,
                               before-after,kind,','.join(map(str,missing)) or '-'))
        print(step,name,kind,f'{before:.7e}',f'{after:.7e}',flush=True)
    check(walk.measured==walk.plans.keys() and not walk.pending,'missing released leaves')
    for s in range(4):
        walk.priorities('A31',s)
    new = dict(old)
    for b in (3,91,97):
        new[b] = ledger.total(b)
        cells = Counter()
        for (f,g,u,s),v in ledger.current[b].items():
            cells[f,s] += ledger.weight[b][f,g,u,s]*v
        log['residual'].extend((b,f,s,t) for (f,s),t in sorted(cells.items()) if t)
        check(sum(cells.values())==new[b],'residual total')
    upper = [(b,v,new[b],min(v,new[b])) for b,v in sorted(old.items())]
    upper.append(('all',*(sum(row[k] for row in upper) for k in (1,2,3))))
    log['upper'] = upper
    headings = {
        'margins':'query minimum_credit bins measured free',
        'obstructions':'leaf slack trigger first second',
        'matched':'leaf site trigger first_exterior second_interior second_exterior readings blocked_sites',
        'priority':'stage slack leaf candidate_weight',
        'transport':'leaf budget group primary slack side trigger previous released discounted selected',
        'actions':'step box group action budget work bytes before proposed after gain kind released_slots',
        'quotes':'step box fee group primary slack ways incumbent proposed selected tariff',
        'residual':'box fee slack weight',
        'upper':'box A30 A31 best'}
    for key,fields in headings.items():
        table(out/f'd2-{key}.tsv',fields,log[key])
    print('d2 all',*upper[-1][1:],flush=True)


if __name__=='__main__':
    main(*map(Path,sys.argv[1:]))
