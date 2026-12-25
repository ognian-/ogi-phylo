"""Price disjoint partitions at the integer search thresholds on matched signed leaves."""
from collections import defaultdict
from itertools import product
from types import SimpleNamespace
from a19_repack import check,records
from a28_reprice import Results
from a31_frontier import model
from a33_price import Measure
from a34_price import Quotes
from a36_slack import SUBJECTS,leaves

KEY='rank group path impact sites cuts'
HEAD=KEY+' method initial pieces separated best'
DETAIL=KEY+' method piece rows tail moment upper'


def split(sites,k):
    return [((tuple((i,-1) for i in sites),-k),),((tuple((i,1) for i in sites),k+1),)]


def partitions(points,words):
    for j,(i,k) in enumerate(points):
        yield (i,),(k,),f'axis{j}',split((i,),k)
    if len(points)==2:
        ids,cuts=map(tuple,zip(*points))
        yield ids,cuts,'grid',[x+y for x,y in product(*(split((i,),k) for i,k in points))]
        yield ids,(sum(cuts),),'sum',split(ids,sum(cuts))
    for ids,start in words:
        lo,hi=split(ids,start)
        lo1,hi1=split(ids,start+1)
        # A true tree spans all distinct words. Their count minus one
        # lower-bounds the sum, but do not assume it on the LP.
        yield ids,(start,start+1),'slack',[lo,hi+lo1,hi1]


def select(roots,n,prior):
    group={a:t for a,t in roots.items() if a[0]==n}
    offered=[]
    for a,t in group.items():
        for path,node in leaves(t,'r'):
            old=node.cap
            node.cap=0
            impact=prior-min(prior,sum(r.upper() for r in group.values()))
            node.cap=old
            offered.append((-impact,-old,a,path,node))
    return sorted(offered)[:2]


def run(root,data,states,panel,roots,previous,mode,prefix='threshold-',select_nodes=select):
    bank=model(data).b
    words=[]
    for ids,a,b in SUBJECTS:
        start=len(set(bank.proof.values(ids)))-1-sum(bank.proof.floor[i] for i in ids)
        words.append((ids,start))
    sites=list(bank.copies)
    splitters=defaultdict(dict)
    for r in records(root/'seed-prices.tsv'):
        n,j,k=map(int,(r['rank'],r['variable'],r['cut']))
        if 0<=j<len(sites):
            splitters[n].setdefault(sites[j],k)
    walks={n:SimpleNamespace(bank=[]) for n in panel.ranks}
    meter=Measure(root,data,panel,walks,prefix,mode)
    meter.fits=Quotes(meter.fits)
    summary=Results(root/'d10-thresholds.tsv',HEAD,mode=='check')
    record=Results(root/'d10-threshold-prices.tsv',DETAIL,mode=='check')
    after=previous.copy()
    for n in panel.ranks:
        if not previous[n]:
            continue
        nodes=select_nodes(roots,n,previous[n])
        for neg,cap,choice,path,node in nodes:
            initial=best=node.cap
            check(-cap==initial and initial,'incorrect leaf')
            choices=list(splitters[n].items())[:2]
            for j,(ids,cuts,name,variants) in enumerate(partitions(choices,words),1):
                key=(n,choice[-1],path,-neg,','.join(map(str,ids)),','.join(map(str,cuts)),name)
                amounts=[]
                for s,additional in enumerate(variants,1):
                    walks[n].bank=list(dict.fromkeys([*states[n].bank,*additional]))
                    tail,moment,_=meter.request((*choice,j,f'{path}.{s}.{name}'),'band',node.need,node.ban)
                    upper=min(initial,moment,tail if tail is not None else initial)
                    amounts.append(upper)
                    record.add((*key,s,len(walks[n].bank),'-'if tail is None else tail,moment,upper))
                candidate=min(initial,sum(amounts))
                if name=='grid':
                    # Use the cheaper cover independently on each row and
                    # column. Never sum two overlapping partitions.
                    first=sum(min(ax0[i],sum(amounts[2*i:2*i+2])) for i in range(2))
                    second=sum(min(ax1[i],sum(amounts[i::2])) for i in range(2))
                    candidate=min(candidate,first,second)
                if name=='axis0':
                    ax0=amounts
                if name=='axis1':
                    ax1=amounts
                best=min(best,candidate)
                summary.add((*key,initial,len(variants),candidate,best))
            node.cap=best
        after[n]=min(previous[n],sum(t.upper()for a,t in roots.items()if a[0]==n))
        print('threshold',n,len(nodes),previous[n]>after[n],flush=True)
    meter.finish()
    summary.finish()
    record.finish()
    return after
