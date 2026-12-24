"""Combine the A29 triples with A28 prices on each fixed credit basis."""
from collections import Counter, defaultdict
from hashlib import sha256
from pathlib import Path
import json
import sys

from a15_d2_report import table
from a23_joint_report import best
from a24_d2_verify import packed
from a28_d2_report import scan_exchange
from a29_d2_exchange import Responses
from a29_d2 import PUB, check, panel, records, recover, request, score, code_arm

PREV = PUB/'A28-B28'
PLAN = PUB/'A29-B29/d2-plan.tsv'


def old_values():
    prev = list(records(PREV/'d2-upper.tsv'))
    values = {int(r['box']):int(r['best']) for r in prev[:-1]}
    check(len(values)==97 and sum(values.values())==int(prev[-1]['best']),'A28 assembly')
    return values


def extend91(p):
    """Classify every fee by the old trigger, keeping the original receiver bound."""
    menus = json.loads((p.old/'choices/91.json').read_text())
    width, = {(int(m).bit_length()+3)//4 for menu in menus for _,m,t in menu}
    fees = {(int(r['slot']),int(r['choice'])):int(r['extra'])
            for r in records(PUB/'A27-B27/d2-fees.tsv') if r['box']=='91'}
    original = {s:m for s,m,c in p.original['probes']}
    group = {obs[424][49]:k for k,obs,keep in p.plans.values()}
    check(len(group)==3,'unexpected observation classes')
    dist = Counter({(0,0):1})
    for j,menu in enumerate(menus):
        changes = Counter()
        for k,(_,m,t) in enumerate(menu):
            for s in (424,427,845,862):
                mask = int(m)>>(4*(width-s))&15
                pooled = original[s][j]
                check(mask==pooled or (j==49 and s in (424,845) and mask&pooled==mask),
                      'new exchange trigger')
            obs = int(m)>>(4*(width-424))&15
            flag = group[obs] if j==49 else 0
            if j==11:
                mask = int(m)>>(4*(width-574))&15
                check(mask in (2,10),'new 574 observation')
                flag = 3*int(mask==10)
            changes[fees.get((j,k),0),flag] += t
        fresh = Counter()
        for (f,g),v in dist.items():
            for (fee,x),t in changes.items():
                fresh[f+fee,g+x] += v*t
        dist = fresh
    return dist


def prior_charts(p,g):
    """Minimum-fee bases in 5 and 3 changed in A28. Higher fees stayed at A27."""
    b = p.b
    if b!=91 and g>=0:
        charts = p.data/'larch3-A28-B28.6yV6R34x/d2/charts'
        paths = {r['axes']:charts/(r['source']+'.json') for r in records(PREV/'d2-charts.tsv')
                 if int(r['box'])==b and int(r['group'])==g}
        paths['12'] = paths['ban']
    else:
        paths = {k:p.folder/f'{b}-{k}-{h}.json' for k,h in {'00':0,**p.jobs}.items()}
    volume = {u:w for (u,i,j,t),w in packed(paths['00']).items()}
    bank = {}
    for key,h in p.jobs.items():
        values = Counter()
        for (u,i,j,cost),v in packed(paths[key]).items():
            if u<32:
                values[u,cost] += v
        bank[key] = h,values
    check(max(volume)<32,'credit radix')
    return volume,bank


def tariff(volume,bank,u,s):
    tables = {k:[raw[u,c] for c in range(h+1)] for k,(h,raw) in bank.items()}
    return best(tables,s,volume[u])


class Parent:
    def __init__(self,data,out,b,old,ledger):
        p = self.p = panel(data,out,b)
        self.b = b
        self.charts = {}
        self.initial,self.weight = {},Counter()
        self.target = {}
        low = min(p.costs)
        dist = Counter()
        for (g,v),(_,obs,ways) in zip(p.choices,p.tuples):
            check(v==ways,'menu mismatch')
            dist[low,g+3*int(b==91 and obs[574][11]==10)] += v
        if b==91:
            all_fees = extend91(p)
            check(Counter({k:v for k,v in all_fees.items() if k[0]==low})==dist,
                  'old trigger weights')
            dist = all_fees
        else:
            for fee,t in p.costs.items():
                if fee>low:
                    dist[fee,-1] = t
        check(all(sum(v for (f,g),v in dist.items() if f==fee)==w
                  for fee,w in p.costs.items()),'fee weights')
        a28 = {(int(r['group']),int(r['primary']),int(r['slack'])):int(r['count'])
               for r in records(PREV/'d2-receipts.tsv') if int(r['box'])==b
               and r['arm']==('joint' if b==91 else 'banned')}
        a27 = {(int(r['primary']),int(r['slack'])):int(r['count'])
               for r in records(PUB/'A27-B27/d2-receipts.tsv') if int(r['box'])==b
               and r['arm']==('exchange' if b==91 else 'direct')}
        net = Counter()
        for (v,k),w in p.small.items():
            net[v-k] += w
        for (fee,g),ways in sorted(dist.items()):
            if g not in self.charts:
                self.charts[g] = prior_charts(p,g)
            volume,bank = self.charts[g]
            target = 'reuse' if b==91 else 'h' if fee>low else str(g//2*2)
            self.target[fee,g] = target
            ledger['classes'].append((b,fee,g,target,ways))
            for u in volume:
                for q,w in net.items():
                    s = u+q-p.row['target']-fee
                    if s<0:
                        continue
                    key = fee,g,u,s
                    self.initial[key] = a28[g%3 if b==91 else g,u,s] if fee==low else a27[u,s]
                    self.weight[key] += ways*w
        self.current = dict(self.initial)
        check(self.total()==old,'A28 parent mismatch')
        self.ledger = ledger

    def total(self):
        return sum(t*self.weight[key] for key,t in self.current.items())

    def improve(self,step,target,additional):
        trial = 0
        for key,v in self.current.items():
            fee,g,u,s = key
            if self.target[fee,g]!=target:
                trial += v*self.weight[key]
                continue
            volume,bank = self.charts[g]
            k = {5:'125',3:'123',91:'413'}[self.b]
            h,values = additional[g%3] if self.b==91 else additional
            # A transported envelope can exceed the old population. The
            # tariff optimizer still retains that population as a fallback.
            alt,receipt = tariff(volume,{**bank,k:(h,values)},u,s)
            trial += alt*self.weight[key]
            self.current[key] = min(alt,v)
            self.ledger['quotes'].append((step,self.b,*key,self.weight[key],v,alt,min(v,alt),receipt))
        return trial

    def refine91(self,step,arm,h,estimates):
        trial = 0
        for key,v in self.current.items():
            fee,g,u,s = key
            if (g>=3)!=(arm[0]=='B') or s>h:
                trial += v*self.weight[key]
                continue
            alt = estimates[g,u,s]
            trial += alt*self.weight[key]
            self.current[key] = min(alt,v)
            self.ledger['quotes'].append((step,self.b,*key,self.weight[key],v,alt,min(v,alt),
                                          'disjoint-413'))
        return trial


def read(out,name):
    return packed(out/f'charts/{name}.json')


def check_margin(hist,free):
    sums = Counter()
    for (u,i,j,t),v in hist.items():
        sums[0,i,j,t] += v
    check(sums==free,'free triple margin')


def interpret(data,out,name,ledger,cache):
    b,arm,h = name.split('-')
    b,h = int(b),int(h)
    transport = arm.endswith('m')
    arm = code_arm(arm)
    hist,free = read(out,name),read(out,name+'-free')
    check_margin(hist,free)
    check(all(0<=u<192 and 1<=min(i,j,t) and score((i,j,t))<=h
              for u,i,j,t in hist),'invalid native profile')
    def aggregate(raw):
        counts = Counter()
        for (u,i,j,t),v in raw.items():
            counts[min(u,32),i,j,t] += v
        return counts
    hist = aggregate(hist)
    for (q,a,r),(old,_) in cache.items():
        if (q,a)==(b,arm) and r<=h and not transport:
            check(old=={k:v for k,v in hist.items() if score(k[1:])<=r},'cap changed margin')
    if not transport:
        cache[b,arm,h] = hist,free
    if arm=='x':
        return None
    if arm=='y':
        def corrected(j):
            return recover(cache[b,'x',h][j],cache[b,'y',h][j],cache[b,'2',h][j],h)
        hist = corrected(0)
        check_margin(hist,corrected(1))
        relaxed = cache[b,'2',h][0]
        for s in range(h+1):
            def projection(raw):
                counts = Counter()
                for (u,i,j,t),v in raw.items():
                    if score((i,j,t))<=s:
                        counts[u,i,j] += v
                return counts
            check(not projection(hist)-projection(relaxed),'invalid restoration')
    p = panel(data,out,b)
    basis = '2' if arm=='y' else arm
    if basis=='h':
        prior = packed(p.folder/f'{b}-12-{p.jobs["12"]}.json')
    else:
        prior = packed(data/f'larch3-A28-B28.6yV6R34x/d2/charts/{b}-{basis}-ban.json')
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
    if transport:
        # Forgetting two grants can move a fixed old primary credit u to
        # u, u-1 or u-2. Upper-bound every nonnegative tariff contribution
        # on that old bin by the sum of those three projected coefficients.
        check(all(v<=sum(prior[u+d,i,j,q] for d in range(3)) for (u,i,j,q),v in observed.items()),
              'transported pair projection exceeded')
        costs = Counter({(u,k):sum(costs[u-d,k] for d in range(3))
                         for u in range(32) for k in range(h+1)})
    else:
        check(not observed-prior,'old pair count exceeded')
    ledger['margins'].append((name,len(hist),sum(hist.values()),sum(costs.values()),
                              sum(observed.values()),sum(v for k,v in prior.items() if k[0]<32)))
    return h,costs


def main(data,out):
    old = old_values()
    ledger = defaultdict(list)
    parents = {b:Parent(data,out,b,old[b],ledger) for b in (5,3,91)}
    histograms = {}
    samples = list(records(out/'d2-cost.tsv'))
    observed = {r['query']:r for r in samples}
    required = {r['query']+suffix for r in records(PLAN)
                for suffix in (('','-free') if r['status']=='ok' else ('',))}
    check(len(observed)==len(samples) and observed.keys()==required and
          all(int(r['nanoseconds'])>0 for r in samples),'unaccounted native work')
    def reuse(step):
        # No new native work. The old pure 91 charts are valid for all fees
        # because the two receiver projections were certified on pooled masks.
        parent = parents[91]
        before = parent.total()
        source = panel(data,data/'larch3-A28-B28.6yV6R34x/d2',91)
        bank = scan_exchange(source,defaultdict(list))
        candidate = parent.improve(step,'reuse',{g:(2,values[2]) for g,values in bank.items()})
        after = parent.total()
        ledger['actions'].append((step,91,'reuse','91-413',2,0,0,before,candidate,after,
                                  before-after,'cached','-'))
    step = 0
    exchange = None
    for r in records(PLAN):
        step += 1
        name = r['query']
        b,arm,h = name.split('-')
        b,h = int(b),int(h)
        if b==91 and exchange is None:
            reuse(step)
            step += 1
            exchange = Responses(data)
            priorities = exchange.priority(parents[91])
            tested = set()
        parent = parents[b]
        raw,free,earned,missing = request(data,out,name)
        digest = sha256((raw+free+str(earned)).encode()).hexdigest()
        check(digest==r['sha256'],'changed counting problem')
        status = observed[name]['status']
        check(status==r['status'] and int(observed[name]['work'])==int(r['work']),
              'changed native acquisition')
        target = code_arm(arm)
        if target in ('x','y'):
            target = '2'
        before = candidate = parent.total()
        work = int(r['work'])
        size = int(observed[name]['bytes'])
        check(size==int(r['bytes']),'changed memory')
        if status=='ok':
            control = observed[name+'-free']
            check(control['status']=='ok' and int(control['work'])==int(r['free_work']),
                  'changed free control')
            work += int(control['work'])
            size = max(size,int(control['bytes']))
            chart = None if b==91 else interpret(data,out,name,ledger,histograms)
            if b==91:
                values = exchange.update(out,arm,h)
                tested.add(arm[1:])
                candidate = parent.refine91(step,arm,h,values)
                target = 'ambiguous' if arm[0]=='B' else 'fixed'
                kind = 'restored' if arm[0]=='B' else 'leaf'
            elif chart is not None:
                candidate = parent.improve(step,target,chart)
                kind = 'restored' if arm=='y' else 'projected' if arm.endswith('m') else 'measured'
            else:
                kind = 'auxiliary'
        else:
            check(status=='memory' and not (out/f'charts/{name}.json').exists(),
                  'failed solve cannot change a count')
            kind = status
        after = parent.total()
        check(after<=min(before,candidate),'lost incumbent')
        ledger['actions'].append((step,b,target,name,h,work,size,before,candidate,after,
                                  before-after,kind,','.join(map(str,missing)) or '-'))
        print(step,name,kind,f'{before:.7e}',f'{after:.7e}',flush=True)
    if not exchange:
        reuse(step+1)
    else:
        final = exchange.priority(parents[91])
        check(tested=={tag for tag,t in priorities.most_common(6)},'different 91 priority set')
        ledger['priority'].extend((tag,int(tag in tested),priorities[tag],final[tag])
                                 for tag in sorted(exchange.plans,key=lambda k:(-priorities[k],k)))
    new = dict(old)
    for b,parent in parents.items():
        new[b] = parent.total()
        cells = Counter()
        for key,v in parent.current.items():
            f,g,u,s = key
            cells[f,s] += parent.weight[key]*v
        ledger['residual'].extend((b,f,s,t) for (f,s),t in sorted(cells.items()) if t)
        check(sum(cells.values())==new[b],'residual total')
    upper = [(b,v,new[b],min(v,new[b])) for b,v in sorted(old.items())]
    upper.append(('all',*(sum(row[k] for row in upper) for k in (1,2,3))))
    ledger['upper'] = upper
    headings = {
        'priority':'query measured old new',
        'classes':'box fee group target ways',
        'margins':'query bins full unbanned observed pair_cap',
        'actions':'step box group action budget work bytes before proposed after gain kind released_slots',
        'quotes':'step box fee group primary slack ways incumbent proposed selected tariff',
        'residual':'box fee slack weight',
        'upper':'box A28 A29 best'}
    for key,fields in headings.items():
        table(out/f'd2-{key}.tsv',fields,ledger[key])
    print('d2 all',*upper[-1][1:],flush=True)


if __name__=='__main__':
    main(*map(Path,sys.argv[1:]))
