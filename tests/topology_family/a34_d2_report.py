"""Reprice A34 while preserving the previous named observations and branch labels."""
from collections import Counter
from functools import cache
from hashlib import sha256
from pathlib import Path
import sys

from a15_d2_report import table
from a24_d2_verify import packed
from a27_joint_menu import fees
from a27_joint_profile import domain
from a29_d2 import score
from a29_d2_report import tariff
from a33_d2_report import Branches as Previous, prior as previous
from a34_d2 import PUB, PLAN, SECONDARY, check, records, problem, secondary
from a34_d2_conflicts import proof
from a34_d2_trigger import exclusions

OLD = PUB/'A33-B33'
BOXES = (3,5,91,*SECONDARY)


@cache
def bank(data,b):
    _,_,jobs,folder,_ = secondary(data,b)
    volume = {u:w for (u,i,j,t),w in packed(folder/f'{b}-00-0.json').items()}
    tables = {}
    for pair,h in jobs.items():
        raw = Counter()
        for (u,i,j,cost),v in packed(folder/f'{b}-{pair}-{h}.json').items():
            raw[u,cost] += v
        tables[pair] = h,raw
    check(max(volume)<32,'credit radix')
    return volume,tables


def prior(data,out):
    ledger,_ = previous(data,out)
    old = list(records(OLD/'d2-upper.tsv'))
    before = {int(r['box']):int(r['best']) for r in old[:-1]}
    check(len(before)==97 and sum(before.values())==int(old[-1]['best']),'A33 partition')
    for r in records(OLD/'d2-quotes.tsv'):
        b = int(r['box'])
        key = tuple(int(r[q]) for q in ('fee','group','primary','slack'))
        check(ledger.current[b][key]==int(r['incumbent']) and
              ledger.weight[b][key]==int(r['ways']),'broken A33 chain')
        ledger.current[b][key] = int(r['selected'])
    for b in SECONDARY:
        row,parent,g,_,minor = domain(data,b)
        dist = fees(data,data/'larch3-A27-B27.vrbzyRru/d2',b,[])
        volume,_ = bank(data,b)
        caps = {(int(r['primary']),int(r['slack'])):int(r['count'])
                for r in records(PUB/'A27-B27/d2-receipts.tsv') if int(r['box'])==b}
        weights = Counter()
        for u in volume:
            for (v,k),w in minor.items():
                for f,t in dist.items():
                    s = u+v-k-row['target']-f
                    if s>=0:
                        weights[f,-1,u,s] += t*w
        for key,w in weights.items():
            ledger.current[b][key] = caps[key[2:]]
            ledger.weight[b][key] = w
        base,_,jobs,folder,cuts = secondary(data,b)
        mass = Counter()
        for k,w in weights.items():
            mass[k[0],k[2],k[3]] += w*caps[k[2:]]
        for k,m in sorted(mass.items()):
            if m:
                ledger.log['targets'].append((b,*k,len(dict(row['parts'])[parent]),len(cuts),m))
    for b in ledger.current:
        check(ledger.total(b)==before[b],'incomplete A33 ledger')
    return ledger,before


class Branches(Previous):
    def __init__(self,ledger,tags):
        super().__init__(ledger)
        self.old = ledger.data/'larch3-A33-B33.E0k2xWC6/d2'
        arms = {r['step']:r['action'].split('-')[1] for r in records(OLD/'d2-actions.tsv')
                if r['box']=='91'}
        for row in records(OLD/'d2-branches.tsv'):
            arm = arms[row['step']]
            key = tuple(int(row[x]) for x in ('reading','primary','slack','side','trigger'))
            cells = self.walk.current[row['leaf'],int(arm[0] in 'ekv')]
            check(arm[1:]==row['leaf'] and cells[key]==int(row['incumbent']),'lost prior branch')
            cells[key] = int(row['selected'])
        ledger.log['priority'].clear()
        self.priorities('A33')
        self.bounds,ledger.log['certificates'] = proof(ledger.data,tags)
        ledger.log['trigger'] = exclusions(ledger.data)[1]

    def overlap(self,arm,h,floor,hist,free):
        for new,suffix in ((hist,''),(free,'-free')):
            def find(stem,limit,required=True):
                for folder in (self.ledger.out,self.old,self.last):
                    path = folder/f'charts/91-{stem}-{limit}{suffix}.json'
                    if path.exists():
                        return packed(path)
                check(not required,'missing prior chart')
            if arm[0] in 'uv':
                bound = find(('j' if arm[0]=='u' else 'k')+arm[1:],h)
                check((new==bound if suffix else not new-bound),'expanded trigger response')
                continue
            if arm[0] in 'jk':
                prior = find(('p' if arm[0]=='j' else 'e')+arm[1:],h)
                observed = Counter()
                for (u,i,j,t,r),v in new.items():
                    observed[u,i,j,t] += v
                check(not observed-prior,'joint projection exceeds triple')
            old = find(arm,h-1,arm[0] in 'pe')
            if old is not None:
                check({k:v for k,v in new.items() if score(k[1:])<h}==
                      {k:v for k,v in old.items() if suffix or k[0]%16>=floor},'grade overlap')

    def apply(self,step,arm,h,floor,hist):
        label = arm[1:]
        _,(required,absent,test,pairs) = self.walk.plans[label]
        raw,cert = Counter(),Counter()
        for (c,i,j,t,*extra),v in hist.items():
            r = extra[0] if extra else 2
            pay = score((i,j,t))+4*max(r-2,0)
            check(c<255 and c%16>=floor and pay<=h and len(extra)==int(arm[0] in 'jkuv'),
                  'wrong exchange grade')
            side,num = divmod(c//32,len(required)+1)
            if num!=len(required) or side>=len(pairs):
                continue
            trigger = c//16%2
            ordinary = 0 if trigger else 2 if 1 in (i,r) else int(j==1)
            debit = self.bounds[label,side,trigger,int(t<=2)]
            for g,(x,y) in enumerate(pairs[side]):
                for slack in range(pay+ordinary+x+y,h+1):
                    key = g,c%16,slack,side,trigger
                    raw[key] += v
                    if slack>=pay+debit+x+y:
                        cert[key] += v
        flag = int(arm[0] in 'ekv')
        cells = self.walk.current[label,flag]
        benefit = Counter()
        for k in sorted(cells):
            g,u,s,side,t = k
            if u>=floor and s<=h:
                before = cells[k]
                if arm[0] in 'uv':
                    if (side,t,s)!=(0,1,0):
                        continue
                    raw[k] = before
                plain = min(before,raw[k])
                cells[k] = min(before,cert[k])
                benefit[g+flag*3,u,s] += plain-cells[k]
                self.ledger.log['branches'].append((step,label,*k,before,raw[k],cert[k],cells[k]))
        return self.walk.aggregate(),benefit


def trial(ledger,mode,name,arm,b,h,floor,hist,free):
    data,out = ledger.data,ledger.out
    price = Counter()
    for k,v in hist.items():
        check(floor<=k[0]<32 and min(k[1:])>=1 and score(k[1:])<=h,'bad high-credit bin')
        charge = score(k[1:])+(max(0,k[4]-2) if b in SECONDARY else 0)
        if charge<=h:
            price[k[0],charge] += v
    if b in SECONDARY:
        _,_,jobs,folder,_ = secondary(data,b)
        for key,x,y,m in [('12',2,3,1),('34',1,4,2)]:
            old = packed(folder/f'{b}-{key}-{jobs[key]}.json')
            observed = Counter()
            for k,v in hist.items():
                cost = max(k[x]-2,0)+m*max(k[y]-2,0)
                if cost<=jobs[key]:
                    observed[k[0],min(2,k[x]),min(2,k[y]),cost] += v
            check(not observed-old,'A27 pair margin exceeded')
        if arm=='named' and h==0:
            previous = packed(out/f'charts/{b}-base-0.json')
            check(not hist-previous and free==packed(out/f'charts/{b}-base-0-free.json'),
                  'named ban added a tree')
        if h:
            for values,suffix in ((hist,''),(free,'-free')):
                old = packed(out/f'charts/{b}-{arm}-0{suffix}.json')
                check({k:v for k,v in values.items() if not score(k[1:])}==
                      {k:v for k,v in old.items() if suffix or k[0]>=floor},'secondary overlap')
        return h,price
    if mode=='second':
        source = 'A30-B30.H0IyfLus' if b==3 else 'A29-B29.mhdFDpuN'
        for values,suffix in ((hist,''),(free,'-free')):
            old = packed(data/f'larch3-A33-B33.E0k2xWC6/d2/charts/{b}-single-1{suffix}.json')
            check({k:v for k,v in values.items() if score(k[1:])<h}==
                  {k:v for k,v in old.items() if suffix or k[0]>=floor},'pure overlap')
            observed = Counter()
            for (u,t,i,j,q),v in values.items():
                observed[u,i,j,t] += v
            bound = packed(data/f'larch3-{source}/d2/charts/{b}-0-2{suffix}.json')
            check(not observed-bound,'four-mark projection exceeds triple')
        return h,price
    previous = '3-2s-1' if arm in ('release','exact') else f'{b}-h-{h}'
    folder = 'A30-B30.H0IyfLus' if previous=='3-h-1' else 'A29-B29.mhdFDpuN'
    for values,suffix in ((hist,''),(free,'-free')):
        def cum(rows):
            totals = Counter()
            for (u,t,i,j,q),v in rows.items():
                for n in range(score((t,i,j,q)),h+1):
                    totals[u,i,j,q,n] += v
            return totals
        if arm in ('loose','release'):
            old = packed(data/f'larch3-{folder}/d2/charts/{previous}{suffix}.json')
            observed = Counter()
            for (u,t,i,j,q),v in values.items():
                observed[u,i,j,t] += v
            check(not observed-old,'released projection exceeds triple')
            if h and (arm=='release' or b==5):
                prior = packed(data/f'larch3-A32-B32.KvjqtxmH/d2/charts/{b}-release-0{suffix}.json')
                check({k:v for k,v in values.items() if not score(k[1:])}==
                      {k:v for k,v in prior.items() if suffix or k[0]>=floor},'A32 overlap')
        elif b==3 and arm=='wide' and h==1:
            # Release 574 on the old triple and remove 1167.
            # The ordinary grants, including the old 574 edge,
            # are identical after recombining the refunds.
            prior = packed(data/f'larch3-{folder}/d2/charts/{previous}{suffix}.json')
            base,fresh = Counter(),Counter()
            for (u,i,j,t),v in prior.items():
                for grade in range(score((i,j,t)),h+1):
                    base[u,i,j,grade] += v
            for (u,t,i,j,q),v in values.items():
                for grade in range(score((i,j,t,q)),h+1):
                    fresh[u,i,j,grade] += v
            check(not fresh-base,'added broad responses')
        else:
            control = 'loose' if arm=='wide' else 'release'
            prior = packed(out/f'charts/{b}-{control}-{h}{suffix}.json')
            check(not cum(values)-cum(prior),'restoring 574 added trees')
        if h and b==3 and arm in ('loose','wide'):
            old = packed(out/f'charts/{b}-{arm}-0{suffix}.json')
            check({k:v for k,v in values.items() if not score(k[1:])}==
                  {k:v for k,v in old.items() if suffix or k[0]>=floor},'broad overlap')
    return h,price


def main(data,out,plan=PLAN):
    ledger,old = prior(data,out)
    log = ledger.log
    tags = {r['query'].split('-')[1][1:] for r in records(plan) if r['query'].startswith('91-')}
    branches = Branches(ledger,tags)
    samples = list(records(out/'d2-cost.tsv'))
    observed = {r['query']:r for r in samples}
    required = [r['query']+s for r in records(plan) for s in
                (('','-free') if r['status']=='ok' else ('',))]
    check(len(observed)==len(samples) and list(observed)==required and
          all(int(r['nanoseconds'])>0 for r in samples),'unaccounted work')
    start = {b:dict(ledger.current[b]) for b in BOXES}
    for step,r in enumerate(records(plan),1):
        name = r['query']
        box,arm,h = name.split('-')
        b,h = int(box),int(h)
        mode,floor,raw,free,bonus,missing = problem(data,out,name)
        check(mode==r['engine'] and floor==int(r['floor']) and
              sha256((raw+free+str(bonus)).encode()).hexdigest()==r['sha256'],'changed input')
        status = observed[name]['status']
        work = int(observed[name]['work'])
        size = int(observed[name]['bytes'])
        check(status==r['status'] and work==int(r['work']) and size==int(r['bytes']),
              'changed native solve')
        before = candidate = ledger.total(b)
        group = arm[1:] if b==91 else '2' if arm in ('exact','release') else '0' if arm=='single' else '-1'
        if status=='ok':
            control = observed[name+'-free']
            check(control['status']=='ok' and int(control['work'])==int(r['free_work']) and
                  int(control['bytes'])==int(r['free_bytes']),'changed free control')
            work += int(control['work'])
            size = max(size,int(control['bytes']))
            hist = packed(out/f'charts/{name}.json')
            free = packed(out/f'charts/{name}-free.json')
            totals = Counter()
            for k,v in hist.items():
                totals[0,*k[1:]] += v
            check(not totals-free,'free projection exceeded')
            log['margins'].append((name,floor,len(hist),sum(hist.values()),sum(free.values())))
            kind = mode
            if b==91:
                branches.overlap(arm,h,floor,hist,free)
                sums,benefit = branches.apply(step,arm,h,floor,hist)
                impact = 0
                if arm[0] in 'uv':
                    kind = 'exclusion'
            else:
                extra = trial(ledger,mode,name,arm,b,h,floor,hist,free)
            candidate = 0
            for key,v in ledger.current[b].items():
                f,g,u,s = key
                if b==91:
                    active = (g>=3)==(arm[0] in 'ekv') and s<=(0 if kind=='exclusion' else h)
                else:
                    active = g==-1 if group=='-1' else g in (int(group),int(group)+1)
                proposed = v
                if u>=floor and active:
                    if b==91:
                        proposed,receipt = sums[g,u,s],'joint-4123' if mode=='joint' else 'joint-412'
                        plain = min(v,proposed+benefit[g,u,s])
                        impact += (plain-min(v,proposed))*ledger.weight[b][key]
                    else:
                        volume,charts = bank(data,b) if b in SECONDARY else ledger.bank(b,g)
                        label = '1236' if b==3 else '1245' if b==5 else '1234'
                        proposed,receipt = tariff(volume,{**charts,label:extra},u,s)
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
        if b==91 and status=='ok':
            check(after<=after+impact<=before,'invalid proof gain')
            log['effects'].append((step,name,before,after+impact,after,impact))
        log['actions'].append((step,b,group,name,h,work,size,before,candidate,after,
                               before-after,kind,','.join(map(str,missing)) or '-'))
        print(step,name,kind,f'{before:.7e}',f'{after:.7e}',flush=True)
    branches.priorities('A34')
    new = dict(old)
    for b in BOXES:
        new[b] = ledger.total(b)
        cells,baseline = Counter(),Counter()
        for key,v in ledger.current[b].items():
            f,g,u,s = key
            w = ledger.weight[b][key]
            cells[f,s] += w*v
            baseline[f,s] += w*start[b][key]
        for (f,s),t in sorted(cells.items()):
            if t:
                log['residual'].append((b,f,s,t))
            if t!=baseline[f,s]:
                log['changed'].append((b,f,s,baseline[f,s],t,baseline[f,s]-t))
        check(sum(cells.values())==new[b],'residual total')
    upper = [(b,v,new[b],min(v,new[b])) for b,v in sorted(old.items())]
    upper.append(('all',*(sum(row[k] for row in upper) for k in (1,2,3))))
    log['upper'] = upper
    headings = {
        'certificates':'leaf side trigger score_bound required absent forced extra compatible_subsets',
        'targets':'box fee primary slack children bans weight',
        'trigger':'edge ambiguous forced extra compatible_subsets',
        'effects':'step action before ordinary certified conditional_gain',
        'margins':'query minimum_credit bins measured free',
        'branches':'step leaf reading primary slack side trigger incumbent ordinary proposed selected',
        'priority':'stage leaf ambiguous slack weight',
        'actions':'step box group action budget work bytes before proposed after gain kind released_slots',
        'quotes':'step box fee group primary slack ways incumbent proposed selected tariff',
        'changed':'box fee slack before after gain',
        'residual':'box fee slack weight',
        'upper':'box A33 A34 best'}
    for key,fields in headings.items():
        table(out/f'd2-{key}.tsv',fields,log[key])
    print('d2 all',*upper[-1][1:],flush=True)


if __name__=='__main__':
    main(*map(Path,sys.argv[1:]))
