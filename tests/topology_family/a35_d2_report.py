"""Reprice the unchanged A34 classes with checked joint observations."""
from collections import Counter
from hashlib import sha256
from pathlib import Path
import sys

from a15_d2_report import table
from a24_d2 import PALETTE
from a24_d2_verify import packed
from a28_d2 import routed
from a29_d2 import score
from a29_d2_report import tariff
from a32_d2 import secondary
from a32_d2_report import boost
from a33_d2_report import prior as previous
from a35_d2 import PUB,PLAN,check,records,problem
from a35_d2_branches import Branches,flag_of

OLD = PUB/'A34-B34'
BOXES = (3,5,52,53,91)


def prior(data,out):
    ledger,_ = previous(data,out)
    old = list(records(OLD/'d2-upper.tsv'))
    before = {int(r['box']):int(r['best']) for r in old[:-1]}
    check(len(before)==97 and sum(before.values())==int(old[-1]['best']),'A34 partition')
    for folder in (PUB/'A33-B33',OLD):
        for r in records(folder/'d2-quotes.tsv'):
            b = int(r['box'])
            if b not in BOXES:
                continue
            key = tuple(int(r[q]) for q in ('fee','group','primary','slack'))
            check(ledger.current[b][key]==int(r['incumbent']) and
                  ledger.weight[b][key]==int(r['ways']),'broken quote chain')
            ledger.current[b][key] = int(r['selected'])
    for b in BOXES:
        check(ledger.total(b)==before[b],'incomplete A34 ledger')
        if b in (52,53):
            for key,v in sorted(ledger.current[b].items()):
                f,g,u,s = key
                if v and ledger.weight[b][key]:
                    ledger.log['targets'].append((b,f,u,s,v*ledger.weight[b][key]))
    return ledger,before


def survey(data,b,h,floor):
    # Original 321 observations versus the two 323 releases.
    rows = []
    for arm in ('wide','loose'):
        fields = list(map(int,secondary(data,b,arm,h,floor-1)[0].split()))
        n = fields[3]
        palette = PALETTE+((3,2,1),)
        tips = fields[11:12+n]
        tips[n],tips[7] = tips[7],tips[n]
        exceptions = sum(1<<j for j,t in enumerate(tips) if t==10)
        check(exceptions==((1<<4)|(1<<n) if arm=='wide' else 0),'changed exceptional tips')
        marks = [tuple(sum(1<<j for j,t in enumerate(tips) if palette[t][i]==a)
                       for a in (1,2)) for i in range(3)]
        cuts = [routed(fields[j]<<64|fields[j+1],(n,7,None))
                for j in range(12+n,len(fields),4)]
        full = (1<<(n+1))-1
        for pivot in range(n+1):
            inner = [x^full if x>>pivot&1 else x for x in cuts]
            joined = sum((x&exceptions).bit_count()>1 for x in inner)
            peak = max(min((x&a).bit_count(),(x&c).bit_count()) for x in inner for a,c in marks)
            rows.append((b,arm,pivot,joined,peak))
    return rows


def trial(data,mode,b,arm,h,floor,hist,free):
    price = Counter()
    for k,v in hist.items():
        minimum = floor-1+int(k[2]==1) if mode=='credit' else floor
        check(minimum<=k[0]<32 and min(k[1:])>=1 and score(k[1:])<=h and v>0,
              'wrong tail reading')
        price[k[0],score(k[1:])] += v
    for new,suffix in ((hist,''),(free,'-free')):
        if mode=='four':
            prefix = data/'larch3-A34-B34.5CDG4dw9/d2/charts'
            old = packed(prefix/f'{b}-{arm}-1{suffix}.json')
            check({k:v for k,v in new.items() if score(k[1:])<2}==
                  {k:v for k,v in old.items() if suffix or k[0]>=floor},'A34 overlap')
            # Release 574 to the old masks, then forget 1167.
            # Cumulative tails must be dominated at each credit.
            prefix = data/'larch3-A30-B30.H0IyfLus/d2/charts'
            old_arm = '2' if arm=='exact' else 'h'
            prior = packed(prefix/f'{b}-{old_arm}-2{suffix}.json')
            base,fresh = Counter(),Counter()
            for (u,i,j,t),v in prior.items():
                for grade in range(score((i,j,t)),3):
                    base[u,i,j,grade] += v
            for (u,t,i,j,q),v in new.items():
                for grade in range(score((t,i,j,q)),3):
                    fresh[u,i,j,grade] += v
            check(not fresh-base,'added three-mark responses')
        else:
            prefix = data/'larch3-A32-B32.KvjqtxmH/d2/charts'
            limit = 1 if mode=='credit' else h-1
            old = packed(prefix/f'{b}-{arm}-{limit}{suffix}.json')
            def keep(k):
                if suffix:
                    return True
                return k[0]>=floor if mode=='tail' else k[0]-int(k[2]==1)>=floor-1
            check({k:v for k,v in new.items() if score(k[1:])<=limit}==
                  {k:v for k,v in old.items() if keep(k)},'A32 overlap')
    if mode=='credit':
        observed = Counter()
        for (u,i,j,t),v in hist.items():
            cost = score((i,j))
            if cost<=2:
                observed[u,min(j,2),min(i,2),cost] += v
        old = packed(data/f'larch3-A27-B27.vrbzyRru/d2/boost/{b}-12-2.json')
        check(not observed-old,'released projection exceeds A27')
    return h,price


def main(data,out,plan=PLAN):
    ledger,old = prior(data,out)
    log = ledger.log
    branches = Branches(ledger)
    samples = list(records(out/'d2-cost.tsv'))
    observed = {r['query']:r for r in samples}
    required = [r['query']+s for r in records(plan) for s in
                (('','-free') if r['status']=='ok' else ('',))]
    check(len(observed)==len(samples) and list(observed)==required and
          all(int(r['nanoseconds'])>0 for r in samples),'unaccounted work')
    start = {b:dict(ledger.current[b]) for b in BOXES}
    actions = []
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
        if mode=='credit':
            log['pivots'].extend(survey(data,b,h,floor))
        group = arm[1:] if b==91 else '2' if arm=='exact' else '0' if arm=='0' else '-1'
        extra = None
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
                branches.prepare(step,arm,h,floor,hist,free)
                kind = 'joint' if group=='xx' else 'partition' if group=='all' else 'incidence'
            else:
                extra = trial(data,mode,b,arm,h,floor,hist,free)
        else:
            check(status=='memory' and not (out/f'charts/{name}.json').exists(),
                  'failed solve cannot change a count')
            kind = status
        actions.append((step,b,name,arm,h,group,kind,floor,extra,work,size,missing))
    print('conditional statements',len(branches.proofs.index),flush=True)
    log.update(branches.proofs.solve())
    for step,b,name,arm,h,group,kind,floor,extra,work,size,missing in actions:
        before = candidate = ledger.total(b)
        if kind!='memory':
            candidate = 0
            basic,pairs = 0,0
            if b==91:
                sums,old_price,pair_price = branches.apply(step,arm,h,floor)
            for key,v in ledger.current[b].items():
                f,g,u,s = key
                if b==91:
                    active = (g>=3)==flag_of(arm) and s<=(0 if arm[0] in 'uv' else h)
                else:
                    active = g==-1 if group=='-1' else g in (int(group),int(group)+1)
                proposed = v
                if u>=floor and active:
                    if b==91:
                        proposed,receipt = sums[g,u,s],'joint-4123'
                        basic += (min(v,proposed+old_price[g,u,s])-min(v,proposed))*ledger.weight[b][key]
                        pairs += (min(v,proposed+pair_price[g,u,s])-min(v,proposed))*ledger.weight[b][key]
                    else:
                        volume,charts = boost(data,b) if b in (52,53) else ledger.bank(b,g)
                        label = '124' if b in (52,53) else '1236' if b==3 else '125' if kind=='tail' else '1245'
                        proposed,receipt = tariff(volume,{**charts,label:extra},u,s)
                    ledger.current[b][key] = min(v,proposed)
                    log['quotes'].append((step,b,*key,ledger.weight[b][key],v,proposed,
                                          min(v,proposed),receipt))
                candidate += proposed*ledger.weight[b][key]
        after = ledger.total(b)
        check(after<=min(before,candidate),'lost incumbent')
        if b==91 and kind!='memory':
            check(after<=after+pairs<=after+basic<=before,'invalid proof gain')
            log['effects'].append((step,name,before,after+basic,after+pairs,after,basic-pairs,pairs))
        log['actions'].append((step,b,group,name,h,work,size,before,candidate,after,
                               before-after,kind,','.join(map(str,missing)) or '-'))
        print(step,name,kind,f'{before:.7e}',f'{after:.7e}',flush=True)
    branches.priorities('A35')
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
        'labels':'step arm bit split',
        'pivots':'box reading slot joined peak_minority',
        'edges':'bit split',
        'projection':'arm slack prior bins measured',
        'pairs':'arm first second compatible statement extra',
        'statements':'statement ambiguous trigger required absent scores proofs extra',
        'proofs':'proof forced absent trigger extra compatible_subsets representative',
        'targets':'box fee primary slack weight',
        'effects':'step action before ordinary paired certified pair_gain extra_gain',
        'margins':'query minimum_credit bins measured free',
        'branches':'step leaf reading primary slack side trigger incumbent ordinary paired proposed selected',
        'priority':'stage leaf ambiguous slack weight',
        'actions':'step box group action budget work bytes before proposed after gain kind released_slots',
        'quotes':'step box fee group primary slack ways incumbent proposed selected tariff',
        'changed':'box fee slack before after gain',
        'residual':'box fee slack weight',
        'upper':'box A34 A35 best'}
    for key,fields in headings.items():
        table(out/f'd2-{key}.tsv',fields,log[key])
    print('d2 all',*upper[-1][1:],flush=True)


if __name__=='__main__':
    main(*map(Path,sys.argv[1:]))
