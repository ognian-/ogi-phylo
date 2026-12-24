"""One more clade price on each nonempty intersection of a root row with a box."""
from copy import copy
from time import process_time_ns

from a19_repack import check, records
from a19_repack_rows import terms, parse_terms
from a28_cut_display import Proposer
from a28_reprice import Results
from a30_read import aligned
from a31_grid import compatible
from a32_boxes import ID, combine
from a33_condition import conditioned

KEY = ID+' group route'
PRICE = KEY+' pivots extra used floor fee weights'
TIME = KEY+' pivots cpu_ns'


def augment(n,p,node,soft):
    """Keep the original column numbering while strengthening the signed row."""
    s = p.frame
    addr = s.keys[n-1]
    old = s.panel[addr]
    u,v = node.need,node.ban
    check(old[0][0]<=u and old[0][1]<=v,'unlicensed group')
    ix = {i:j for j,i in enumerate(s.b.copies)}
    extra = []
    def append(row):
        body,rhs = row
        extra.append((tuple((ix[i],a) for i,a in body),rhs))
    s.panel[addr] = ((u,v,*old[0][2:]),*old[1:])
    try:
        s.setup(n)
        for k in sorted(s.c.raised):
            body,rhs = s.b.rows[k]
            append((body,rhs+1))
        for k in sorted(s.active):
            s.license(len(s.b.rows)+k)
            append(s.cuts[k])
    finally:
        s.panel[addr] = old
        s.setup(n)
    # A true tree displaying the additional mark must also pay these floors.
    base = soft.evaluate(u)
    for x,col in p.bits.items():
        if x in u|v or not compatible(u,[x]):
            continue
        scores = soft.evaluate(u|{x})
        for i,j in ix.items():
            lo = max(p.bounds[j][0],base[j]-s.b.proof.floor[i])
            hi = scores[j]-s.b.proof.floor[i]
            if hi>lo:
                extra.append((((j,1),(col,lo-hi)),lo))
    q = copy(p)
    before = set(p.rows)
    q.rows = p.rows+[row for row in dict.fromkeys(extra) if row not in before]
    return q


class Fit:
    def __init__(self,root,mode):
        self.mode = mode
        self.solvers = {}
        self.models = {}
        path,stamp = root/'focused-prices.tsv',root/'focused-times.tsv'
        self.fits = self.pivots = self.cpu = self.paid = 0
        if mode!='fit':
            self.prices = iter(records(path,PRICE.split()))
            self.times = iter(records(stamp,TIME.split()))
        else:
            self.times = Results(stamp,TIME,False)
        if mode!='ledger':
            self.sheet = Results(path,PRICE,mode!='fit')

    def request(self,key,p=None,bounds=None,tests=None,item=None,soft=None):
        self.fits += 1
        if self.mode!='fit':
            r = next(self.prices)
            pivots = int(r['pivots'])
            aligned(r,KEY,key)
            check(pivots>=0 and 0<=int(r['used'])<=int(r['extra']),'wrong focused bill')
            t = next(self.times)
            aligned(t,KEY+' pivots',(*key,pivots))
            check(int(t['cpu_ns'])>0,'unpaid focused fit')
            self.cpu += int(t['cpu_ns'])
            self.pivots += pivots
            self.paid += int(r['used'])
            if self.mode=='ledger':
                return
            weights = parse_terms(r['weights'])
        start = process_time_ns()
        tag = key[0],key[-2]
        if tag not in self.models:
            self.models[tag] = augment(key[0],p,item,soft)
        q = self.models[tag]
        if self.mode=='fit':
            if tag not in self.solvers:
                objective = q.objective+[0]*(len(q.bounds)-len(q.objective))
                self.solvers[tag] = Proposer(q,objective)
            _,pivots,weights = self.solvers[tag].solve(bounds)
        price = conditioned(q,bounds,weights)
        extra = len(q.rows)-len(p.rows)
        used = sum(k>=len(p.rows) for k in weights)
        self.sheet.add((*key,pivots,extra,used,price[0],terms(price[1]),terms(weights)))
        if self.mode=='fit':
            self.times.add((*key,pivots,process_time_ns()-start))
        tests.extend((price,combine(price,tests[1])))

    def finish(self):
        if self.mode!='ledger':
            self.sheet.finish()
        if self.mode=='fit':
            self.times.finish()
        else:
            check(next(self.prices,None) is None and next(self.times,None) is None,'unread focused fit')
        return dict(focused=self.fits,focused_pivots=self.pivots,focused_ns=self.cpu,used=self.paid)
