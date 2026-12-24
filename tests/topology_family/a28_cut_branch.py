"""Fresh wave-19 branch panel. Replay prices independently of the search priority."""
from argparse import ArgumentParser
from collections import Counter
from fractions import Fraction
from pathlib import Path
from a19_repack import check, pin, records, table
from a19_repack_rows import CAP, DEN, terms
from a20_separate import UNIT, verify_primal
from a25_modes_base import BASE, writer
from a26_lift_reserve import BRANCH, RESULT
from a27_lift_follow import endpoint
from a27_lift_reprice import Prior
from a27_lift_reserve import attempt
from a27_modes_base import current, acquire
from a27_modes_follow import A27, SEED

WIDTH = 128
POINT = "rank bank vector"
PANEL = "position rank box piece path incoming"
TRIAL = "position rank box piece path bank gap nodes pivots strict integral"


def address(row):
    return int(row['box']), int(row['piece']), row['path']


def targets(s, data):
    old = {address(r):int(r['effective']) for r in records(data/A27/'proof/limits.tsv')}
    check(set(old)==set(s.keys),'missing A27 parents')
    return [(s.keys.index(k)+1, k, old[k]) for k in sorted(old,key=lambda k:(-old[k],k)) if old[k]]


class Memory(Prior):
    """Estimate both child gains separately from frozen records. Hold out entire boxes."""
    def __init__(self, path, omit):
        gain, count, parents = Counter(), Counter(), {}
        for r in records(path,BRANCH.split()):
            if int(r['box'])==omit:
                continue
            n,p = int(r['rank']),r['branch']
            num = int(r['numerator'])
            parents[n,p] = int(r['split']),num
            if len(p)>1:
                site,previous = parents[n,p[:-1]]
                edge = site,p[-1]
                gain[edge] += min(DEN//10,max(0,num-previous))
                count[edge] += 1
        check(count,'no seed edges')
        self.mean = max(1,sum(gain.values())//sum(count.values()))
        self.cost = {e:(gain[e]+4*self.mean)//(count[e]+4) for e in count}
        self.details = [('-' if omit is None else omit,*e,count[e],gain[e],self.mean,self.cost[e])
                        for e in sorted(count)]


def stream(path, fields, fit):
    return writer(path,fields) if fit else records(path,fields.split())


def witness(n, bank, s, extra, fit, points, captured, branch_path):
    if fit:
        check(captured,'missing integral solution')
        raw = terms({i:v*UNIT for i,v in captured.items()})
        points.writerow((n,bank,raw))
    else:
        p = next(points)
        check((int(p['rank']),p['bank'])==(n,bank),'wrong witness address')
        raw = p['vector']
    x = verify_primal(s.b,s.c,raw,[s.cuts[j] for j in sorted(s.active)]+extra)
    check(all(v%UNIT==0 for v in x.values()),'fractional endpoint')
    v = {i:j//UNIT for i,j in x.items()}
    endpoint(branch_path,s,n,bank,v)
    return v


def main(run,data,fit):
    s = current(run,data)
    if not fit:
        from a28_tight import install
        install(s.b)
    panel = targets(s,data)[:WIDTH]
    s.targets = [n for n,k,total in panel]
    table(run/'panel.tsv',PANEL,((i,n,*k,total) for i,(n,k,total) in enumerate(panel,1)))
    src = data/A27/'modes/seed-prices.tsv'
    pin(src,SEED)
    priors = {k: Memory(src,k) for k in [None]+sorted({k[0] for _,k,_ in panel})}
    table(run/'d10-cuts-history.tsv','omit site branch observations gain mean shrunk',
          (r for p in priors.values() for r in p.details))
    acquire(run,s,fit)
    branch_path = run/'branches.tsv'
    prices = stream(branch_path,BRANCH,fit)
    points = stream(run/'points.tsv',POINT,fit)
    results,summary = [],[]
    for z,r in enumerate(records(run/'base.tsv',BASE.split()),1):
        n = int(r['rank'])
        s.setup(n)
        gap = CAP-Fraction(int(r['numerator']),int(r['denominator']))
        if s.audit(r):
            summary.append((z,n,*s.k,'base',float(gap),0,int(r['pivots']),1,0))
            continue
        arms = [('memory',priors[None])]
        if z<=32:
            arms += [('held',priors[s.k[0]]),('direct',None)]
        for bank,rule in arms:
            capture = {}
            row = attempt(n,gap,s,bank,[],95,prices,fit,rule,capture)
            results.append(row)
            found = int(not row[-1] and row[9]<95)
            if found:
                witness(n,bank,s,[],fit,points,capture,branch_path)
            summary.append((z,n,*s.k,bank,float(gap),row[9],row[11],row[-1],found))
            print(z,n,bank,row[9],row[-1],found,flush=True)
    if not fit:
        check(next(prices,None) is None and next(points,None) is None,'unconsumed branch receipts')
    table(run/'branch-results.tsv',RESULT,results)
    table(run/'d10-cuts-trials.tsv',TRIAL,summary)


if __name__=='__main__':
    p = ArgumentParser(description=__doc__)
    p.add_argument('run', type=Path)
    p.add_argument('data', type=Path)
    p.add_argument('--fit',action='store_true')
    a = p.parse_args()
    main(a.run,a.data,a.fit)
