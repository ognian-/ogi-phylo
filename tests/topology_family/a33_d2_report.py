"""A33. Keep the same named resolution through every disjoint price test."""
from collections import Counter, defaultdict
from hashlib import sha256
from pathlib import Path
import sys

from a15_d2_report import table
from a24_d2_verify import packed
from a29_d2 import score
from a29_d2_report import tariff
from a31_d2_exchange import Exchange
from a32_d2_report import prior as previous
from a33_d2_conflicts import certificate
from a33_d2 import PUB, PLAN, check, records, problem

A31,A32 = PUB/'A31-B31',PUB/'A32-B32'
BOXES = (3,5,91)


def prior(data,out):
    ledger,_ = previous(data,out)
    old = list(records(A32/'d2-upper.tsv'))
    before = {int(r['box']):int(r['best']) for r in old[:-1]}
    check(len(before)==97 and sum(before.values())==int(old[-1]['best']),'A32 partition')
    for r in records(A32/'d2-quotes.tsv'):
        b = int(r['box'])
        key = tuple(int(r[q]) for q in ('fee','group','primary','slack'))
        check(ledger.current[b][key]==int(r['incumbent']) and
              ledger.weight[b][key]==int(r['ways']),'broken A32 chain')
        ledger.current[b][key] = int(r['selected'])
    for b in ledger.current:
        check(ledger.total(b)==before[b],'incomplete A32 ledger')
    return ledger,before


class Branches:
    def __init__(self,ledger):
        self.ledger = ledger
        self.last = ledger.data/'larch3-A31-B31.hrSfmI5A/d2'
        walk = self.walk = Exchange(ledger.data,self.last,ledger.weight[91],defaultdict(list))
        for r in records(A31/'d2-actions.tsv'):
            if r['box']=='91':
                walk.observe(r['action'].split('-')[1],int(r['budget']))
        check(not walk.pending and len(walk.measured)==30,'incomplete old partition')
        self.priorities('A32')

    def priorities(self,stage):
        weights = Counter()
        for (f,g,u,s),w in self.ledger.weight[91].items():
            weights[g,u,s] += w
        mass = Counter()
        for (tag,flag),cells in self.walk.current.items():
            for (g,u,s,side,t),v in cells.items():
                mass[tag,flag,s] += weights[g+3*flag,u,s]*v
        for key,v in sorted(mass.items()):
            if v:
                self.ledger.log['priority'].append((stage,*key,v))

    def overlap(self,name,arm,h,floor,hist,free):
        tag = arm[1:]
        if arm[0] in 'pq':
            for suffix in ('','-free'):
                path = f'charts/{name}{suffix}.json'
                check((self.last/path).read_bytes()==(self.ledger.out/path).read_bytes(),
                      'A31 control failed')
            return
        if arm[0] in 'uv':
            stem = 'j' if arm[0]=='u' else 'k'
            prior = self.ledger.out/f'charts/91-{stem}{tag}-{h}'
            check(not hist-packed(Path(str(prior)+'.json')) and
                  free==packed(Path(str(prior)+'-free.json')),'exclusion widened response')
            return
        if arm[0] in 'jk':
            folder,stem = ((self.last,'p') if arm[0]=='j' else (self.ledger.out,'e'))
            for new,suffix in ((hist,''),(free,'-free')):
                bound = packed(folder/f'charts/91-{stem}{tag}-{h}{suffix}.json')
                observed = Counter()
                for (u,i,j,t,r),v in new.items():
                    observed[u,i,j,t] += v
                check(not observed-bound,'four-mark projection exceeds 1042')
                if h==2:
                    first = packed(self.ledger.out/f'charts/91-{arm}-1{suffix}.json')
                    check({k:v for k,v in new.items() if score(k[1:])<h}==
                          {k:v for k,v in first.items() if suffix or k[0]%16>=floor},
                          'four-mark overlap')
            return
        if h>1:
            for new,suffix in ((hist,''),(free,'-free')):
                old = packed(self.ledger.out/f'charts/91-{arm}-{h-1}{suffix}.json')
                check({k:v for k,v in new.items() if score(k[1:])<h}==
                      {k:v for k,v in old.items() if suffix or k[0]%16>=floor},
                      '91 coefficient overlap')
        else:
            # At every fixed incidence label and pair of unchanged
            # scores, fixing a tip can raise the third score by at
            # most one. Releasing it has the converse effect.
            for new,suffix in ((hist,''),(free,'-free')):
                fixed,loose = (packed(self.last/f'charts/91-{j}{tag}-1{suffix}.json')
                               for j in ('p','q'))
                def cumulative(values,keep):
                    dist = Counter()
                    for (u,i,j,t),v in values.items():
                        k = (u,i,t) if keep else (u,j)
                        for s in range(score((i,j,t)),h+1):
                            dist[*k,s] += v
                    return dist
                p,e = cumulative(fixed,True),cumulative(new,True)
                check(not p-e and all(e[*k,0]<=p[*k,1] for *k,_ in e),
                      'fixed 221 exceeds exact 231')
                check(not cumulative(new,False)-cumulative(loose,False),
                      'exact 231 exceeds relaxed 333')

    def apply(self,step,arm,h,floor,hist):
        # The third score now belongs to 1042. On three-mark
        # readings a dummy fourth score of two drops both the
        # 163 group payment and its conditional charge.
        label = arm[1:]
        _,spec = self.walk.plans[label]
        required,absent,test,pairs = spec
        result = Counter()
        for (c,i,j,t,*extra),v in hist.items():
            r = extra[0] if extra else 2
            pay = score((i,j,t))+4*max(r-2,0)
            check(c<255 and c%16>=floor and pay<=h and len(extra)==int(arm[0] in 'jkuv'),
                  'banned or low-credit 91 coefficient')
            side,num = divmod(c//32,len(required)+1)
            if num!=len(required) or side>=len(pairs):
                continue
            trigger = c//16%2
            if not trigger:
                # The new surcharge shares the old receivers. Use
                # only the stronger payment proved on this tree.
                debit = 2 if 1 in (i,r) else int(j==1)
                if extra and (label=='11' or (label=='22' and t<=2)):
                    debit = 2
                pay += debit
            for g,(x,y) in enumerate(pairs[side]):
                for slack in range(pay+x+y,h+1):
                    result[g,c%16,slack,side,trigger] += v
        cells = self.walk.current[label,int(arm[0] in 'ekv')]
        for k in sorted(cells):
            g,u,s,side,t = k
            if u>=floor and s<=h:
                if arm[0] in 'uv' and (s or t):
                    continue
                before = cells[k]
                cells[k] = min(before,result[k])
                self.ledger.log['branches'].append((step,label,*k,before,result[k],cells[k]))
        return self.walk.aggregate()


def trial(ledger,mode,name,arm,b,h,floor,hist,free):
    data = ledger.data
    price = Counter()
    for k,v in hist.items():
        check(floor<=k[0]<32 and min(k[1:])>=1 and score(k[1:])<=h,'bad high-credit bin')
        price[k[0],score(k[1:])] += v
    for values,suffix in ((hist,''),(free,'-free')):
        if mode=='tail':
            old = packed(data/f'larch3-A31-B31.hrSfmI5A/d2/charts/3-{arm}-4{suffix}.json')
        else:
            old = packed(data/f'larch3-A32-B32.KvjqtxmH/d2/charts/{b}-single-0{suffix}.json')
        check({k:v for k,v in values.items() if score(k[1:])<h}==
              {k:v for k,v in old.items() if suffix or k[0]>=floor},'prior grade overlap')
        if mode=='four':
            observed = Counter()
            for (u,t,i,j,q),v in values.items():
                observed[u,i,j,t] += v
            bound = packed(data/f'larch3-A29-B29.mhdFDpuN/d2/charts/{b}-0-1{suffix}.json')
            check(not observed-bound,'four-mark projection exceeds triple')
    if mode=='tail':
        _,bank = ledger.bank(b,int(arm))
        limit,old = bank['12']
        observed = Counter()
        for (u,i,j,t),v in hist.items():
            if score((i,j))<=limit:
                observed[u,score((i,j))] += v
        check(not observed-old,'tail exceeds old pair')
    return h,price


def main(data,out,plan=PLAN):
    ledger,old = prior(data,out)
    log = ledger.log
    branches = Branches(ledger)
    log['certificates'] = list(certificate(data))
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
        group = arm[1:] if b==91 else arm if mode=='tail' else '0'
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
                branches.overlap(name,arm,h,floor,hist,free)
                if arm[0] in 'ejkuv':
                    sums = branches.apply(step,arm,h,floor,hist)
                    if arm[0] in 'uv':
                        kind = 'exclusion'
                else:
                    kind = 'control'
            else:
                extra = trial(ledger,mode,name,arm,b,h,floor,hist,free)
            candidate = 0
            for key,v in ledger.current[b].items():
                f,g,u,s = key
                active = ((g>=3)==(arm[0] in 'ekv') and s<=(0 if kind=='exclusion' else h)
                          and kind!='control' if b==91
                          else g in (int(group),int(group)+1))
                proposed = v
                if u>=floor and active:
                    if b==91:
                        proposed,receipt = sums[g,u,s],'joint-4123' if mode=='joint' else 'joint-412'
                    else:
                        volume,bank = ledger.bank(b,g)
                        label = '123' if mode=='tail' else ('1236' if b==3 else '1245')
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
        log['actions'].append((step,b,group,name,h,work,size,before,candidate,after,
                               before-after,kind,','.join(map(str,missing)) or '-'))
        print(step,name,kind,f'{before:.7e}',f'{after:.7e}',flush=True)
    branches.priorities('A33')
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
        'certificates':'site edge mandatory extra conflicts compatible_subsets',
        'margins':'query minimum_credit bins measured free',
        'branches':'step leaf reading primary slack side trigger incumbent proposed selected',
        'priority':'stage leaf ambiguous slack weight',
        'actions':'step box group action budget work bytes before proposed after gain kind released_slots',
        'quotes':'step box fee group primary slack ways incumbent proposed selected tariff',
        'changed':'box fee slack before after gain',
        'residual':'box fee slack weight',
        'upper':'box A32 A33 best'}
    for key,fields in headings.items():
        table(out/f'd2-{key}.tsv',fields,log[key])
    print('d2 all',*upper[-1][1:],flush=True)


if __name__=='__main__':
    main(*map(Path,sys.argv[1:]))
