"""Measure four additional readings under the same d10 histogram caps."""
from argparse import ArgumentParser
from copy import copy
from multiprocessing import get_context
from pathlib import Path
from resource import getrusage,RUSAGE_SELF
from time import monotonic, monotonic_ns, process_time_ns, sleep

from a19_repack import check
from a19_repack_rows import parse_terms
from a24_volume import Factors
from a27_modes_base import population
from a27_entropy import price_at
from a27_moment import SCALES
from a28_reprice import ADDR, BANKS, FEES, Results, panel
from a28_tail import Budget, Overflow, contains, cover, histogram, rounded, scalar

STAGES = 'incoming block soft single equal cover joint best'
LIMITS = ADDR+' '+STAGES
TRIAL = ADDR+' arm marks ta tb status tail products slots peak i j'
TIMES = ADDR+' arm cpu_ns wall_ns worker_kib'
MOMENT = ADDR+' bank scale bound'
ARMS = ('block','soft','double','equal','cover','joint')


def attempt(arm,a,b,operation,baseline=None):
    """Cover reuses the equal-sum histogram. Bill both steps to its arm."""
    start = monotonic_ns()
    user = process_time_ns()
    budget = Budget() if baseline is None else copy(baseline[2])
    payload = None
    status,tail,i,j = 'ok','-','-','-'
    try:
        if arm=='cover':
            tail,i,j = operation(budget)
        else:
            payload = operation(budget)
            tail = sum(payload.values())
    except Overflow as e:
        status = str(e)
    cpu = process_time_ns()-user
    wall = monotonic_ns()-start
    if baseline is not None:
        cpu += baseline[1][1]
        wall += baseline[1][2]
        if tail=='-':
            tail = baseline[0][5]
    timing = arm,cpu,wall,getrusage(RUSAGE_SELF).ru_maxrss
    row = (arm,len(a[1].keys()|b[1].keys()),a[0],b[0],status,tail,
           budget.work,budget.bins,budget.peak,i,j)
    return row,timing,budget,payload


def fallback(arm,why):
    return (arm,0,'-','-',why,'-',0,0,0,'-','-'),(arm,0,0,0),None,None


def cap(incoming,trial):
    value = trial[0][5]
    return incoming if value=='-' else min(incoming,value)


def calculate(job):
    address,incoming,need,certs = job
    f = Factors(297,need,frozenset())
    moments = []
    tests = []
    singles = []
    prices = []
    empty = 0,{}
    for bank,cert in zip(BANKS,certs,strict=True):
        bound,scale = min((price_at(f,cert,s)[-1],s) for s in SCALES)
        price = rounded(cert,8)
        prices.append(price)
        trial = attempt(bank,price,empty,lambda meter:scalar(f,price,meter))
        moments.append((*address,bank,scale,bound))
        tests.append(trial)
        singles.append(cap(bound,trial))
    block = min(incoming,singles[0])
    soft = min(block,singles[1])
    # Compare one more histogram per arm, keeping the same scalar baseline.
    winner = int(singles[1]<=singles[0])
    alt = rounded(certs[winner],16)
    double = (attempt('double',alt,empty,lambda meter:scalar(f,alt,meter))
              if soft else fallback('double','zero'))
    tests.append(double)
    single = cap(soft,double)
    X,Y = prices
    ta,A = X
    tb,B = Y
    if not soft:
        reason = 'zero'
    elif contains(ta,A,tb,B):
        reason = 'block-implies'
    elif contains(tb,B,ta,A):
        reason = 'soft-implies'
    else:
        reason = None
    if reason:
        tests.extend(fallback(arm,reason) for arm in ARMS[3:])
    else:
        combined = ta+tb,{x:A.get(x,0)+B.get(x,0) for x in A.keys()|B.keys()}
        equal = attempt('equal',combined,empty,lambda meter:scalar(f,combined,meter))
        ha,hb,hs = tests[0][3],tests[1][3],equal[3]
        def strips(meter):
            if hs is None:
                raise Overflow(equal[0][4])
            if ha is None or hb is None:
                raise Overflow('missing')
            return cover(ta,tb,ha,hb,hs,meter)
        strips_trial = attempt('cover',X,Y,strips,equal)
        joint = attempt('joint',X,Y,lambda meter:histogram(f,X,Y,meter))
        if joint[3] is not None:
            # Every row, column and diagonal restriction fits the corresponding
            # scalar tail whenever that scalar pass completed.
            for h,fn in ((ha,lambda x,y:x),(hb,lambda x,y:y),(hs,lambda x,y:x+y)):
                if h is None:
                    continue
                rest = h.copy()
                for pair,v in joint[3].items():
                    x = fn(*pair)
                    rest[x] = rest.get(x,0)-v
                check(all(z>=0 for z in rest.values()),'impossible projected mass')
            if strips_trial[0][5]!='-':
                check(joint[0][5]<=strips_trial[0][5],'joint exceeds cover')
        tests.extend([equal,strips_trial,joint])
    eq = cap(single,tests[3])
    covered = cap(eq,tests[4])
    joint = cap(single,tests[5])
    limits = (*address,incoming,block,soft,single,eq,covered,joint,min(covered,joint))
    return limits,moments,[(*address,*t[0]) for t in tests],[(*address,*t[1]) for t in tests]


def run(root,data,workers,replay,follow=False):
    from a24_search import rank
    start = monotonic()
    work = panel(data)
    pool = population(data)
    keys = rank(pool)
    stream = (root/'d10-coefficients.tsv').open()
    check(stream.readline().split()==FEES.split(),'wrong price fields')

    def next_fee():
        line = stream.readline()
        # Optional overlap with the proposal stage. Only consume completed
        # records and validate the same ordered addresses in either mode.
        while follow and not line.endswith('\n'):
            sleep(0.1)
            line += stream.readline()
        check(line.endswith('\n'),'truncated price')
        return dict(zip(FEES.split(),line[:-1].split('\t'),strict=True))

    def jobs(batch):
        for z,(k,incoming) in batch:
            a,b = next_fee(),next_fee()
            n = int(a['rank'])
            address = z,n,*k
            for line,bank in zip((a,b),BANKS,strict=True):
                check(1<=n<=len(keys) and k==keys[n-1] and
                      tuple(line[x] for x in (ADDR+' bank').split())==tuple(map(str,(*address,bank))),
                      'wrong address')
            certs = [(int(r['floor']),parse_terms(r['fee'])) for r in (a,b)]
            yield address,incoming,pool[k][0][0],certs

    ordered = list(enumerate(work,1))
    out = [Results(root/f'd10-price-{name}.tsv',fields,replay)
           for name,fields in (('limits',LIMITS),('moments',MOMENT),('trials',TRIAL))]
    if not replay:
        out.append(Results(root/'d10-price-times.tsv',TIMES,False))
    with get_context('fork').Pool(workers) as workers_pool:
        for batch in (ordered[:73],ordered[73:]):
            for limit,moments,tests,times in workers_pool.imap(calculate,jobs(batch)):
                out[0].add(limit)
                for r in moments:
                    out[1].add(r)
                for r in tests:
                    out[2].add(r)
                if not replay:
                    for r in times:
                        out[3].add(r)
                if limit[0] in (1,5,20,73,2092) or limit[0]%100==0:
                    print(f'{limit[0]}/2092 paired tails in {monotonic()-start:.1f}s',flush=True)
    check(not stream.read(1),'extra price')
    stream.close()
    for result in out:
        result.finish()


if __name__=='__main__':
    p = ArgumentParser(description=__doc__)
    p.add_argument('out',type=Path)
    p.add_argument('data',type=Path)
    p.add_argument('--workers',type=int,default=5)
    p.add_argument('--check',action='store_true')
    p.add_argument('--follow',action='store_true',help='wait for proposal rows as written')
    a = p.parse_args()
    run(a.out,a.data,a.workers,a.check,a.follow)
