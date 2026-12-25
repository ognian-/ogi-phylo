"""Price slack zero, one and >=2 as disjoint events in a fixed signed leaf.

Compare the bare bands with the individual and simultaneous word
conditions under the same event. Only their smaller count can be used.
"""
from collections import Counter
from itertools import product
from pathlib import Path
from types import SimpleNamespace
import sys

from a19_repack import check
from a28_reprice import Results
from a31_frontier import model
from a33_price import Measure
from a34_price import Quotes
from a34_projection import components
from a35_center import merger
from a36_proof import build,price
from a36_transfer import indices,PAIRS,pair

MIDPOINT=(((167,306,336,375,489,575),16,23),
          ((167,306,336,445,489,575),16,23),
          ((167,306,336,489,493,575),8,15))
SUBJECTS=PAIRS+MIDPOINT
HEAD='rank group path impact sites a b words saving upper plain single common adopted'
DETAIL='rank group path sites slack arm rows tail moment upper'


def conditions(bank,sites,a,b):
    floor=bank.proof.floor
    words=sorted(set(bank.proof.values(sites)))
    h=len(words)-1-sum(floor[i]for i in sites)
    sums=[]
    for s in (0,1,2):
        band=[(tuple((i,1)for i in sites),h+s)]
        if s<2:band.append((tuple((i,-1)for i in sites),-h-s))
        sums.append(band)
    singles=[[],[]]
    for mask in range((1<<len(sites))-1):
        ids=indices(len(sites),mask)
        r=components(words,ids)
        paid=sum(floor[sites[i]]for i in ids)
        gain=merger(words,ids,r)
        for k,rhs in enumerate((r-1-paid,r-1-gain-paid)):
            if rhs>0:
                singles[k].append((tuple((sites[i],1)for i in ids),rhs))
    _,(r,d,m,alpha,raw)=pair(bank,sites,a,b)
    # On slack exactly one, the same inserted word has to serve both.
    weights=Counter(sites[j]for mask in (a,b)for j in indices(len(sites),mask))
    rhs=r-2-m-sum(floor[i]*z for i,z in weights.items())
    common=(tuple(sorted(weights.items())),rhs)
    return len(words),m,[(0,'bare',sums[0]),(1,'bare',sums[1]),(2,'bare',sums[2]),
            (0,'single',sums[0]+singles[0]),(1,'single',sums[1]+singles[1]),
            (1,'common',sums[1]+singles[1]+[common])]


def leaves(node,path):
    if not node.upper():return
    if not node.kids:
        yield path,node
    for name,kid in node.kids:
        yield from leaves(kid,name)


def choose(roots,n,prior):
    group={a:t for a,t in roots.items()if a[0]==n}
    offered=[]
    for a,t in group.items():
        for path,node in leaves(t,'r'):
            old=node.cap
            node.cap=0
            impact=prior-min(prior,sum(r.upper() for r in group.values()))
            node.cap=old
            offered.append((-impact,-old,a,path,node))
    v,_,a,path,node=min(offered)
    return a,path,node,-v


def run(root,data,states,panel,roots,previous,mode):
    bank=model(data).b
    profiles={z:conditions(bank,*z)for z in SUBJECTS}
    walks={n:SimpleNamespace(bank=[])for n in panel.ranks}
    meter=Measure(root,data,panel,walks,'slack-',mode)
    meter.fits=Quotes(meter.fits)
    summary=Results(root/'d10-slack.tsv',HEAD,mode=='check')
    record=Results(root/'d10-slack-bills.tsv',DETAIL,mode=='check')
    after=previous.copy()
    for n in panel.ranks:
        if not previous[n]:continue
        choice,path,node,impact=choose(roots,n,previous[n])
        initial=best=node.cap
        for k,(sites,a,b) in enumerate(SUBJECTS,1):
            words,saving,variants=profiles[sites,a,b]
            head=(n,choice[-1],path)
            tag=','.join(map(str,sites))
            prices={}
            for s,kind,additional in variants:
                walks[n].bank=list(dict.fromkeys(states[n].bank+additional))
                tail,moment,_=meter.request((*choice,k,f'{path}.{s}.{kind}'),'band',node.need,node.ban)
                prices[s,kind]=upper=min(initial,moment,tail if tail is not None else initial)
                record.add((*head,tag,s,kind,len(walks[n].bank),'-'if tail is None else tail,moment,upper))
            total=[prices[s,'bare']for s in (0,1,2)]
            first=min(initial,sum(total))
            for s in (0,1):total[s]=min(total[s],prices[s,'single'])
            second=min(initial,sum(total))
            total[1]=min(total[1],prices[1,'common'])
            third=min(initial,sum(total))
            best=min(best,third)
            check(initial>=first>=second>=third>=best,'invalid disjoint cap')
            summary.add((*head,impact,tag,a,b,words,saving,initial,first,second,third,best))
        node.cap=best
        after[n]=min(previous[n],sum(t.upper()for a,t in roots.items()if a[0]==n))
        print('slack',n,initial>best,previous[n]>after[n],flush=True)
    meter.finish()
    summary.finish()
    record.finish()
    return after


if __name__=='__main__':
    root,data=map(Path,sys.argv[1:3])
    states=build(root,data,'check')
    panel,_,roots,first,post,_=price(root,data,states,'check')
    run(root,data,states,panel,roots,post,sys.argv[3])
