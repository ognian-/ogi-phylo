"""One insertion serving every colour cut. Include choices that lose a component."""
from collections import Counter
from functools import lru_cache
from itertools import combinations,product
from time import process_time_ns
from pathlib import Path
import sys

from a19_repack import check,records
from a19_repack_rows import terms
from a28_reprice import Results
from a31_frontier import model
from a33_grow import charge
from a34_projection import components,ranks
from a35_center import trials
from a35_colour import Study as Colour
from a36_proof import A35
from a36_transfer import indices,norm,measured

METRICS=('projections ordinary tight slack higher deficient0 deficient1 single solo joint '
         'negative pairs conditions witness_reads proposed')
META='cohort rank wave'
DETAIL='sites cost status first second options saved alpha body rhs'
FIELDS=META+' '+METRICS


def take(v,mask):
    return tuple(x for j,x in enumerate(v)if mask>>j&1)


def text(g):
    return ','.join(map(str,g))or '-'


def panels(bank,source):
    rows=list(records(source/'d10-colour-rows.tsv'))
    centers={tuple(map(int,r['sites'].split(',')))for r in rows if
             r['cohort']=='prior'and r['kind']=='disconnected'}
    centers.add(next(tuple(map(int,r['sites'].split(',')))for r in rows if
                     r['cohort']=='live'and r['kind']=='conditional'and len(r['sites'].split(','))==6))
    return sorted(centers|{tuple(sorted(set(g)-{i}|{j}))for g in centers for i in g
                           for j in bank.copies if j not in g})


def candidates(words):
    # A positive net saving needs two neighbours in separate components.
    # Two neighbours changing only the same column would be adjacent.
    touches=Counter()
    for i,letters in enumerate(zip(*words)):
        reach=set()
        for word in words:
            for a in set(letters):
                reach.add(word[:i]+(a,)+word[i+1:])
        touches.update(reach-set(words))
    return (None,*(v for v in sorted(touches)if touches[v]>=2))


def savings(words,mask,options):
    fixed=indices(len(words[0]),mask)
    # Label components once for all insertions, then count contacts.
    components_by_name={}
    n=0
    links={}
    for v in words:
        for i in range(len(v)):
            if i not in fixed:
                links.setdefault((i,v[:i]+v[i+1:]),set()).add(v)
    for v in words:
        if v in components_by_name:continue
        n+=1
        stack=[v]
        while stack:
            w=stack.pop()
            if w in components_by_name:continue
            components_by_name[w]=n
            for i in range(len(v)):
                if i not in fixed:stack.extend(links[i,w[:i]+w[i+1:]]-components_by_name.keys())
    gains=[0]
    for v in options[1:]:
        seen=set()
        for i in range(len(v)):
            for y in links.get((i,v[:i]+v[i+1:]),()):seen.add(components_by_name[y])
        gains.append(len(seen)-1)
    return n,measured(words,fixed),tuple(gains)


def affine(g,floors,n,masks,parts,alpha):
    # 2 sum c(C) + alpha c(S) >= 2 sum (r(C)-1) + alpha (N-1)
    coeff=Counter({i:alpha for i in g})
    for mask in masks:
        for i in take(g,mask):coeff[i]+=2
    raw=2*(parts-len(masks))+alpha*(n-1)
    return norm(coeff,raw-sum(floors[i]*v for i,v in coeff.items()))


def test(g,words,cost,floors,stats):
    stats['projections']+=1
    s=sum(cost)-len(words)+1
    if s<0:
        stats['ordinary']+=1
        h=len(words)-1-sum(floors[i]for i in g)
        return 'ordinary',-1,-1,0,0,0,(tuple((i,1)for i in g),h)
    if s>1:
        stats['higher']+=1
        return
    stats['slack'if s else'tight']+=1
    failed=list(ranks(words,cost))
    if not failed:return
    stats[f'deficient{s}']+=1
    options=candidates(words)
    metrics={}
    live={*range(len(options))}
    solo=False
    def add(mask):
        r,d,gains=savings(words,mask,options)
        need=r-1-sum(take(cost,mask))
        stats['conditions']+=1
        stats['witness_reads']+=len(gains)
        metrics[mask]=r,d,gains,need
        return metrics[mask]
    for mask,parts in failed:
        r,d,gains,need=add(mask)
        check(parts==r and need>0,'wrong cut components')
        best=max(gains)
        alpha=min(2*(r-d),2*(len(g)-mask.bit_count()-1),max(r-d,2*best))
        if 2*need>alpha*s:
            if s:stats['single']+=1
            return ('single'if s else'tight'),mask,-1,len(options),best,alpha,\
                affine(g,floors,len(words),[mask],r,alpha)
        accepted={j for j,y in enumerate(gains)if y>=need}
        solo|=not accepted
        live.intersection_update(accepted)
    check(s==1,'failed zero slack missed')
    previously=bool(live)
    # Even if the intersection is already empty, keep all potentially
    # tight constraints for testing two-cut certificates.
    if live and any(not list(ranks([*words,options[j]],cost))for j in live):
        return
    for mask in range((1<<len(g))-1):
        if mask in metrics:continue
        r,d,gains,need=add(mask)
        check(need<=0 and min(gains)>=-1,'missed deficit')
        if need<0:
            del metrics[mask]
            continue
        live.intersection_update(j for j,v in enumerate(gains)if v>=need)
    check(not live,'independent graph accepted infeasible transcript')
    tag='solo'if solo else'negative'if previously else'joint'
    stats[tag]+=1
    winners=[]
    for a,b in combinations(sorted(metrics),2):
        r,d,x,y=metrics[a]
        t,h,z,w=metrics[b]
        save=max(u+v for u,v in zip(x,z,strict=True))
        alpha=max(2*save,r+t-d-h)
        if 2*(y+w)>alpha:
            winners.append((alpha,a,b,save,affine(g,floors,len(words),(a,b),r+t,alpha)))
    if winners:
        stats['pairs']+=1
        alpha,a,b,save,row=min(winners)
        return tag,a,b,len(options),save,alpha,row
    return tag,-1,-1,len(options),-1,-1,None


class Probe:
    def __init__(self,root,data,bank,mode,name,sites=None):
        self.bank=bank
        self.fit=mode=='fit'
        self.panel=panels(bank,data/A35)if sites is None else sites
        self.bills=Results(root/f'd10-{name}.tsv',FIELDS,not self.fit)
        self.rows=Results(root/f'd10-{name}-cases.tsv',META+' '+DETAIL,not self.fit)
        self.costs=Results(root/f'{name}-times.tsv',META+' cpu_ns',False)if self.fit else None
        self.observed=lru_cache(None)(lambda g:sorted(set(bank.proof.values(g))))
        self.metrics=Counter()
        self.failures=set()

    def request(self,addr,x):
        start=process_time_ns()
        stats=Counter()
        output=[]
        for g in self.panel:
            words=self.observed(g)
            cost=tuple(self.bank.proof.floor[i]+x.get(i,0)for i in g)
            result=test(g,words,cost,self.bank.proof.floor,stats)
            if result is None:continue
            tag,a,b,n,m,alpha,row=result
            if row:
                body,h=row
                check(sum(x.get(i,0)*v for i,v in body)<h,'not an active rejection')
                if row not in output:output.append(row)
            if tag in ('joint','negative','solo'):self.failures.add((g,cost))
            self.rows.add((*addr,text(g),text(cost),tag,a,b,n,m,alpha,
                           terms(dict(row[0]))if row else'-',row[1]if row else'-'))
        stats['proposed']=len(output)
        self.bills.add((*addr,*(stats[k]for k in METRICS.split())))
        self.metrics.update(stats)
        if self.costs:self.costs.add((*addr,process_time_ns()-start))
        print('common words',*addr,dict(stats),flush=True)
        return output

    def close(self):
        self.bills.finish()
        self.rows.finish()
        if self.costs:self.costs.finish()


def historical(root,data,mode):
    p=Probe(root,data,model(data).b,mode,'prior-words')
    for addr,x in trials(data/A35,data):p.request(addr,x)
    p.close()
    h=p.metrics
    check((h['slack'],h['single'],h['solo'],h['joint'],h['negative'],len(p.failures))==
          (4614,3,0,6,12,9),'changed historical common-word test')
    return sorted(p.failures)


class Study(Colour):
    def __init__(self,root,data,bank,mode):
        super().__init__(root,data,bank,mode)
        pressure=[int(q['site'])for q in records(data/A35/'d10-all-pressures.tsv')]
        self.order['live']=list(dict.fromkeys([*pressure,*self.grow.sites]))
        self.probe=Probe(root,data,bank,mode,'words')

    def earlier(self):
        # The verified 70 retained rows are present at every seed.
        return []

    def request(self,cohort,n,wave,x):
        base=super().request(cohort,n,wave,x)
        extra=self.probe.request((cohort,n,wave),x)
        return list(dict.fromkeys([*base,*extra]))

    def finish(self):
        super().finish()
        self.probe.close()


if __name__=='__main__':
    root,data=map(Path,sys.argv[1:3])
    historical(root,data,sys.argv[3])
