"""Price A30 on the same fee, attachment, grant and slack cells as A29."""
from collections import Counter, defaultdict
from functools import cache
from hashlib import sha256
from pathlib import Path
import sys

from a15_d2_report import table
from a24_d2_verify import packed
from a29_d2 import panel, score
from a29_d2_report import prior_charts, tariff, check_margin
from a30_d2 import PUB, OMIT, check, records, problem
from a30_d2_exchange import Obstructions, certificate


PREV = PUB/'A29-B29'
PLAN = PUB/'A30-B30/d2-plan.tsv'


def old_values():
    prev = list(records(PREV/'d2-upper.tsv'))
    values = {int(r['box']):int(r['best']) for r in prev[:-1]}
    check(len(values)==97 and sum(values.values())==int(prev[-1]['best']),'A29 assembly')
    return values


def study(data,out,r,bonus,log):
    name = r['query']
    box,arm,h = name.split('-')
    b,h = int(box),int(h)
    p = panel(data,out,b)
    hist = packed(out/f'charts/{name}.json')
    free = packed(out/f'charts/{name}-free.json')
    skip = len(OMIT[arm[1:]])
    threshold = int(r['floor'])
    prefix = int(r['prefix'])
    check(all(0<=u<=32+sum(bonus) and min(i,j,t)>=1 and score((i,j,t))<=h
              for u,i,j,t in hist),'invalid bin')
    if r['engine']=='native':
        check_margin(hist,free)
    else:
        def raw(k):
            return k[0]-sum(w for w,x in zip(bonus,k[1:]) if x==1)
        def selected(k):
            return raw(k)<32 and raw(k)+k[1:1+prefix].count(1)>=threshold+prefix
        check(not skip and all(map(selected,hist)),'unpaid truncation')
        # The complete A29 chart and its free control must be recovered
        # coefficient for coefficient over their common credit and score range.
        base = {'3-0':'3-0-1','3-2':'3-2s-1','3-h':'3-h-0',
                '5-0':'5-0-2','5-h':'5-h-1'}[box+'-'+arm]
        old = data/'larch3-A29-B29.mhdFDpuN/d2/charts'
        for values,suffix in ((hist,''),(free,'-free')):
            prior = packed(old/(base+suffix+'.json'))
            overlap = {k:v for k,v in values.items() if score(k[1:])<=int(base[-1])}
            check(overlap=={k:v for k,v in prior.items() if suffix or selected(k)},
                  'A29 overlap failure')
        # A lower-credit follow-up must reproduce every previously visible
        # coefficient on the overlap, even with a different final rooting.
        if b==3 and threshold+sum(bonus)==15:
            other = packed(out/f'charts/3-{arm}-{h+1}.json')
            check({k:v for k,v in hist.items() if k[0]>=16}==
                  {k:v for k,v in other.items() if k[0]>=16 and score(k[1:])<=h},
                  'A30 tail overlap failure')
        plain = Counter()
        for (u,i,j,t),v in hist.items():
            plain[0,i,j,t] += v
        check(not plain-free,'unrestricted count exceeded')
    if arm[0]=='h':
        prior = packed(p.folder/f'{b}-12-{p.jobs["12"]}.json')
    else:
        prior = packed(data/f'larch3-A28-B28.6yV6R34x/d2/charts/{b}-{arm[0]}-ban.json')
    observed = Counter()
    costs = Counter()
    for (u,i,j,t),v in hist.items():
        if u>=32:
            continue
        x,y = (i,j) if b==3 else (j,i)
        pay = score((x,y))
        if pay<=p.jobs['12']:
            observed[u,min(2,x),min(2,y),pay] += v
        costs[u,score((i,j,t))] += v
    check(all(v<=sum(prior[u+d,i,j,q] for d in range(skip+1))
              for (u,i,j,q),v in observed.items()),'pair projection exceeded')
    # A missing original grant is still counted in the old credit, so one
    # projected cell can contribute to several possible old credit cells.
    envelope = Counter({(u,k):sum(costs[u-d,k] for d in range(skip+1))
                        for u in range(32) for k in range(h+1)})
    floor = threshold+sum(bonus) if r['engine']!='native' else 0
    log['margins'].append((name,floor,len(hist),sum(hist.values()),sum(free.values()),
                           sum(observed.values()),sum(v for k,v in prior.items() if k[0]<32)))
    return floor,(h,envelope)


class Ledger:
    def __init__(self,data,out,old):
        self.data,self.out = data,out
        self.log = defaultdict(list)
        self.exchange = None
        self.current = defaultdict(dict)
        self.weight = defaultdict(dict)
        for r in records(PREV/'d2-quotes.tsv'):
            b = int(r['box'])
            k = tuple(int(r[q]) for q in ('fee','group','primary','slack'))
            if k in self.current[b]:
                check(self.current[b][k]==int(r['incumbent']) and
                      self.weight[b][k]==int(r['ways']),'broken A29 chain')
            self.current[b][k] = int(r['selected'])
            self.weight[b][k] = int(r['ways'])
        self.initial = {b:dict(c) for b,c in self.current.items()}
        for b in self.current:
            check(self.total(b)==old[b],'incomplete A29 ledger')

    def total(self,b):
        return sum(t*self.weight[b][k] for k,t in self.current[b].items())

    @cache
    def bank(self,b,g):
        return prior_charts(panel(self.data,self.out,b),g)

    def evaluate(self,step,r,bonus):
        name = r['query']
        box,arm,h = name.split('-')
        b,h = int(box),int(h)
        if b==91:
            if self.exchange is None:
                self.exchange = Obstructions(self.data,self.out)
            if arm[0]=='J':
                for x,(a,c) in certificate(self.data,arm[1:]).items():
                    self.log['obstructions'].append((arm[1:],hex(x),hex(a),hex(c)))
            extra = self.exchange.apply(arm,h)
            if extra is None:
                return self.total(b),self.total(b)
        else:
            floor,additional = study(self.data,self.out,r,bonus,self.log)
        trial = single = 0
        for key,v in self.current[b].items():
            f,g,u,s = key
            if b==91:
                relevant = (g>=3)==(arm[0] in 'BL') and s<=h
            else:
                relevant = u>=floor and arm[0]==('h' if g<0 else str(g//2*2))
            if relevant:
                if b==91:
                    alt,receipt = extra[g,u,s],'joint-1042'
                else:
                    volume,bank = self.bank(b,g)
                    chart = '123' if b==3 else '125'
                    alt,receipt = tariff(volume,{**bank,chart:additional},u,s)
                self.current[b][key] = min(v,alt)
                self.log['quotes'].append((step,b,*key,self.weight[b][key],v,alt,min(v,alt),receipt))
            else:
                alt = v
            trial += alt*self.weight[b][key]
            single += min(self.initial[b][key],alt if relevant else self.initial[b][key])*self.weight[b][key]
        return trial,single


def main(data,out,plan=PLAN):
    old = old_values()
    ledger = Ledger(data,out,old)
    log = ledger.log
    samples = list(records(out/'d2-cost.tsv'))
    observed = {r['query']:r for r in samples}
    required = {r['query']+suffix for r in records(plan)
                for suffix in (('','-free') if r['status']=='ok' else ('',))}
    check(len(observed)==len(samples) and observed.keys()==required and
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
        group = arm[1:] if b==91 else arm[0]
        if status=='ok':
            control = observed[name+'-free']
            check(control['status']=='ok' and int(control['work'])==int(r['free_work']),
                  'changed free control')
            work += int(control['work'])
            size = max(size,int(control['bytes']))
            candidate,single = ledger.evaluate(step,r,bonus)
            if b==91:
                kind = {'A':'leaf','B':'restored','J':'obstruction','K':'auxiliary','L':'restored'}[arm[0]]
            else:
                kind = 'projected' if arm[1:] else 'tail'
                log['comparison'].append((name,','.join(map(str,sorted(OMIT[arm[1:]]))) or '-',
                                          old[b],single,old[b]-single,work))
        else:
            check(status=='memory' and not (out/f'charts/{name}.json').exists(),
                  'failed solve cannot change a count')
            kind = status
        after = ledger.total(b)
        check(after<=min(before,candidate),'lost incumbent')
        log['actions'].append((step,b,group,name,h,work,size,before,candidate,after,
                               before-after,kind,','.join(map(str,missing)) or '-'))
        print(step,name,kind,f'{before:.7e}',f'{after:.7e}',flush=True)
    new = dict(old)
    for b in ledger.current:
        new[b] = ledger.total(b)
        cells = Counter()
        for key,v in ledger.current[b].items():
            f,g,u,s = key
            cells[f,s] += ledger.weight[b][key]*v
        log['residual'].extend((b,f,s,t) for (f,s),t in sorted(cells.items()) if t)
        check(sum(cells.values())==new[b],'residual total')
    upper = [(b,v,new[b],min(v,new[b])) for b,v in sorted(old.items())]
    upper.append(('all',*(sum(row[k] for row in upper) for k in (1,2,3))))
    log['upper'] = upper
    headings = {
        'margins':'query minimum_credit bins measured free observed pair_cap',
        'obstructions':'leaf trigger first second',
        'comparison':'query omitted A29 standalone gain work',
        'actions':'step box group action budget work bytes before proposed after gain kind released_slots',
        'quotes':'step box fee group primary slack ways incumbent proposed selected tariff',
        'residual':'box fee slack weight',
        'upper':'box A29 A30 best'}
    for key,fields in headings.items():
        table(out/f'd2-{key}.tsv',fields,log[key])
    print('d2 all',*upper[-1][1:],flush=True)


if __name__=='__main__':
    main(*map(Path,sys.argv[1:]))
