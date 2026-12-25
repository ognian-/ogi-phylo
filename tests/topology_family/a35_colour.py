"""One unit of slack in the charged Hamming graph, at matched colour-test counts."""
from collections import Counter
from hashlib import sha256
from math import gcd
from time import process_time_ns

from a19_repack import check, records
from a19_repack_rows import terms, parse_terms
from a28_reprice import Results
from a30_read import aligned
from a31_grid import pairs, triples
from a33_grow import Growth, pack, BIAS, WIDTH
from a34_data import A33
from a34_frontier import RANKS
from a34_projection import LIMIT, components, ranks
from a35_data import A34

KEY = 'cohort rank wave arm'
WORK = (KEY+' width candidates projections tight slack shared subsets failed ordinary older '
        'improved sharper rows inspected extensions digest')
ROW = KEY+' sites removed cells parts distinct slack paid old alpha kind body rhs actual'
FEE = KEY+' cpu_ns'
ARMS = ('tight','split')


def inequality(g,c,m,r,d,floor):
    """Forbid colours C. Adding a word merges at most |S−C| components."""
    a = min(r-d,len(g)-len(c)-1)
    check(0<=a and len(c)<len(g) and set(c)<=set(g),'bad colour projection')
    body = Counter(c)
    body.update({i:a for i in g})
    rhs = r-1+a*(m-1)-sum(floor[i]*z for i,z in body.items())
    unit = gcd(rhs,*body.values())
    check(unit and rhs>0,'empty colour cut')
    return tuple(sorted((i,z//unit) for i,z in body.items() if z)),rhs//unit


def verify(bank,x,sites,fixed,m,r,d,s,paid,old,a,kind,cut):
    words = set(bank.proof.values(sites))
    indices = [sites.index(i) for i in fixed]
    cost = {i:x.get(i,0)+bank.proof.floor[i] for i in sites}
    check(m==len(words) and r==components(words,indices) and
          d==len({tuple(w[k] for k in indices) for w in words}),'wrong graph')
    check(0<=s==sum(cost.values())-m+1<=1 and paid==sum(cost[i] for i in fixed)
          and d-1<=paid and old==r-d and a==min(old,len(sites)-len(fixed)-1)
          and paid+a*s<r-1 and kind==('disconnected' if not fixed else 'conditional'),
          'wrong colour obstruction')
    check(cut==inequality(sites,fixed,m,r,d,bank.proof.floor),'wrong row')
    return cut


def cells(grow,g):
    current = [(grow.entire,())]
    for i in g:
        current = [(q,word+(k,)) for u,word in current
                   for k,v in enumerate(grow.b.patterns[i]) if (q:=u&v)]
    return current


def run(key,grow,x,order,budget=None):
    """A34 order exactly on the tight arm. Charge extensions separately."""
    bank = grow.b
    costs = {i:bank.proof.floor[i]+x.get(i,0) for i in grow.sites}
    check(0<=min(costs.values())<=max(costs.values())<BIAS,'wrong paid changes')
    limit = grow.high+pack(costs.values())
    seeds = [g for g,v in grow.list if all(i in x for i in g) and sum(x[i] for i in g)==v]
    queue = dict.fromkeys(seeds,())
    batches,stats,output = {},[],[]
    proposed = set()
    for size in (3,4,5,6):
        prior = None if budget is None else budget[size]
        chosen = list(queue) if prior is None else sorted(queue,key=queue.get)[:len(prior)]
        check(prior is None or len(chosen)==len(prior),'unmatched subset budget')
        batches[size] = set(chosen)
        tally = Counter(candidates=len(queue),projections=len(chosen),
                        shared=len(chosen) if prior is None else len(prior.intersection(chosen)),
                        subsets=len(chosen)*((1<<size)-1))
        queue = {}
        for g in chosen:
            obs = cells(grow,g)
            cost = [costs[i] for i in g]
            slack = sum(cost)-len(obs)+1
            check(0<=slack<=int(prior is not None),'bad growth prediction')
            tally['slack' if slack else 'tight'] += 1
            for bits,r in ranks([w for u,w in obs],cost):
                tally['failed'] += 1
                ids = [j for j in range(size) if bits>>j&1]
                c = tuple(g[j] for j in ids)
                d = len({tuple(w[j] for j in ids) for u,w in obs})
                paid = sum(costs[i] for i in c)
                if paid<d-1:
                    tally['ordinary'] += 1
                    continue
                old = r-d
                a = min(old,size-len(c)-1)
                tally['sharper'] += int(a<old)
                if paid+a*slack>=r-1:
                    continue
                tag = 'improved' if paid+old*slack>=r-1 else 'older'
                tally[tag] += 1
                kind = 'conditional' if c else 'disconnected'
                cut = inequality(g,c,len(obs),r,d,bank.proof.floor)
                if cut not in proposed:
                    check(cut==verify(bank,x,g,c,len(obs),r,d,slack,paid,old,a,kind,cut),
                          'different projected cut')
                    proposed.add(cut)
                    body,h = cut
                    actual = sum(x.get(i,0)*v for i,v in body)
                    check(h>actual,'missed allocation')
                    output.append((*key,','.join(map(str,g)),','.join(map(str,c)) or '-',
                                   len(obs),r,d,slack,paid,old,a,kind,terms(dict(body)),h,actual))
                    tally['rows'] += 1
            if size==6 or prior is None and size>3 and len(queue)>=LIMIT:
                continue
            fees = [grow.fees(u) for u,w in obs]
            test = limit+slack*grow.ones-sum(fees)
            if prior is None:
                quota = [len(order),len(order)] if size==3 else [2,2]
                for i in order:
                    positive = int(i in x)
                    if i in g or not quota[positive]:
                        continue
                    tally['inspected'] += 1
                    if (test>>(WIDTH*grow.index[i]))&4095!=BIAS:
                        continue
                    q = tuple(sorted((*g,i)))
                    queue[q] = ()
                    quota[positive] -= 1
                    tally['extensions'] += 1
                    if not any(quota) or len(queue)>=LIMIT:
                        break
            else:
                # The high bit of 1023 + (number of child cells - 1)
                # says exactly whether that site split this particular cell.
                split = sum(((grow.high-grow.ones+z)>>10)&grow.ones for z in fees)
                options = [[],[]]
                for j,i in enumerate(order):
                    if i in g:
                        continue
                    tally['inspected'] += 1
                    shift = WIDTH*grow.index[i]
                    s = ((test>>shift)&4095)-BIAS
                    if s in (0,1):
                        count = (split>>shift)&4095
                        options[int(i in x)].append((-count,-s,j,i))
                for pool in options:
                    for rank in sorted(pool)[:len(order) if size==3 else 4]:
                        q = tuple(sorted((*g,rank[-1])))
                        tally['extensions'] += 1
                        priority = *rank,q
                        if q not in queue or priority<queue[q]:
                            queue[q] = priority
        digest = sha256(repr(chosen).encode()).hexdigest()
        stats.append((*key,size,*(tally[k] for k in WORK.split()[5:-1]),digest))
    return batches,stats,output


class Study:
    def __init__(self,root,data,bank,mode):
        self.fit,self.ledger = mode=='fit',mode=='ledger'
        self.stats = Results(root/'d10-colours.tsv',WORK,not self.fit)
        self.rows = Results(root/'d10-colour-rows.tsv',ROW,not self.fit)
        path = root/'colour-times.tsv'
        self.costs = Results(path,FEE,False) if self.fit else iter(records(path,FEE.split()))
        if self.ledger:
            self.work = iter(records(root/'d10-colours.tsv',WORK.split()))
            self.read = iter(records(root/'d10-colour-rows.tsv',ROW.split()))
        else:
            self.grow = Growth(bank,tuple(triples(bank,pairs(bank))))
            self.order = {}
            for cohort,src in [('prior',A33),('live',A34)]:
                pressure = [int(r['site']) for r in records(data/src/'d10-all-pressures.tsv')]
                order = list(dict.fromkeys([*pressure,*self.grow.sites]))
                check(set(order)==set(self.grow.sites),'foreign pressure site')
                self.order[cohort] = order
        self.data = data

    def request(self,cohort,n,wave,x):
        budget = None
        found = []
        balance = {}
        for arm in ARMS:
            key = cohort,n,wave,arm
            begin = process_time_ns()
            if self.ledger:
                stats = [tuple(next(self.work).values()) for _ in range(4)]
                output = [tuple(next(self.read).values()) for _ in range(sum(int(r[-4]) for r in stats))]
            else:
                budget,stats,output = run(key,self.grow,x,self.order[cohort],budget)
            elapsed = process_time_ns()-begin
            counts = Counter()
            for width,line in enumerate(stats,3):
                self.stats.add(line)
                r = dict(zip(WORK.split(),map(str,line),strict=True))
                aligned(r,KEY+' width',(*key,width))
                q = Counter({k:int(r[k]) for k in WORK.split()[5:-1]})
                check(min(q.values())>=0 and q['candidates']>=q['projections']==q['tight']+q['slack']
                      and q['subsets']==q['projections']*(2**width-1) and q['shared']<=q['projections']
                      and q['failed']>=q['ordinary']+q['older']+q['improved'] and
                      q['older']+q['improved']>=q['rows'],'wrong subset bill')
                if arm=='tight':
                    check(q['slack']==q['improved']==0,'baseline changed')
                    balance[width] = q['subsets']
                else:
                    check(q['subsets']==balance[width],'unequal bill')
                counts.update(q)
            check(len(output)==counts['rows'],'wrong row count')
            for line in output:
                self.rows.add(line)
                r = dict(zip(ROW.split(),map(str,line),strict=True))
                aligned(r,KEY,key)
                body,h = tuple(parse_terms(r['body']).items()),int(r['rhs'])
                check(sum(x.get(i,0)*v for i,v in body)==int(r['actual'])<h,'wrong candidate')
                if (body,h) not in found:
                    found.append((body,h))
            if self.fit:
                self.costs.add((*key,elapsed))
            else:
                r = next(self.costs)
                aligned(r,KEY,key)
                check(int(r['cpu_ns'])>0,'unpaid projection')
            if not self.ledger:
                print('colour',*key,dict(counts),round(elapsed/1e9,3),flush=True)
        return found

    def earlier(self):
        found = []
        for phase in RANKS:
            for r in records(self.data/A34/phase/'offers.tsv'):
                n,w = int(r['rank']),int(r['wave'])
                for cut in self.request('prior',n,w,parse_terms(r['physical'])):
                    if cut not in found:
                        found.append(cut)
        return found

    def finish(self):
        self.stats.finish()
        self.rows.finish()
        if self.fit:
            self.costs.finish()
        else:
            check(next(self.costs,None) is None,'unread colour costs')
        if self.ledger:
            check(next(self.work,None) is None and next(self.read,None) is None,'unread colours')
