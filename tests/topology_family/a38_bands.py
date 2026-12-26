"""Matched prices for the first two and the first three paid score coordinates."""
from collections import defaultdict
from itertools import product
from types import SimpleNamespace
from a19_repack import check,records
from a28_reprice import Results
from a31_frontier import model
from a33_price import Measure
from a34_price import Quotes
from a37_bands import select,split
from a38_cover import code,groups,compute,METHODS,uses

KEY='rank group path sites cuts'
TRIAL=KEY+' initial method prices upper'
DETAIL=KEY+' name piece rows tail moment upper'
DUAL=KEY+' method vertices constraints pivots mass weight numerator denominator'


def offers(points):
    for ids in groups(len(points)):
        sites,cuts=zip(*(points[j]for j in ids),strict=True)
        for t,terms in enumerate(product(*(split((i,),k)for i,k in zip(sites,cuts,strict=True)))):
            yield 'g'+code(ids),t,sum(terms,())
        if len(ids)>1:
            for t,terms in enumerate(split(sites,sum(cuts))):
                yield 's'+code(ids),t,terms


def run(root,data,states,panel,roots,previous,mode):
    sites=list(model(data).b.copies)
    splitters=defaultdict(dict)
    for r in records(root/'seed-prices.tsv'):
        n,j,k=map(int,(r['rank'],r['variable'],r['cut']))
        if 0<=j<len(sites):
            splitters[n].setdefault(sites[j],k)
    walks={n:SimpleNamespace(bank=[])for n in panel.ranks}
    meter=Measure(root,data,panel,walks,'threshold-',mode)
    meter.fits=Quotes(meter.fits)
    summary,record,cert=[Results(root/f'd10-{file}.tsv',fields,mode=='check') for file,fields in
            [('thresholds',TRIAL),('threshold-prices',DETAIL),('threshold-dual',DUAL)]]
    after=previous.copy()
    for n in panel.ranks:
        if not previous[n]:continue
        nodes=select(roots,n,previous[n])
        points=list(splitters[n].items())[:3]
        check(len(points)==3 and nodes,'insufficient paid axes')
        codes=tuple(','.join(map(str,col))for col in zip(*points,strict=True))
        for _,cap,choice,path,node in nodes:
            initial=node.cap
            check(-cap==initial and initial,'incorrect leaf')
            key=n,choice[-1],path,*codes
            proposals={}
            for j,(name,piece,addition)in enumerate(offers(points),1):
                walks[n].bank=list(dict.fromkeys([*states[n].bank,*addition]))
                tail,moment,_=meter.request((*choice,j,f'{path}.{piece}.{name}'),'band',node.need,node.ban)
                upper=min(initial,moment,tail if tail is not None else initial)
                record.add((*key,name,piece,len(walks[n].bank),'-'if tail is None else tail,moment,upper))
                bucket=proposals.setdefault(name,[])
                check(len(bucket)==piece and upper>=0,'wrong price label')
                bucket.append(upper)
            values,results=compute(len(points),dict(proposals,root=initial))
            for receipt in results:
                cert.add((*key,*receipt))
            for method in METHODS:
                count=sum(len(v)for name,v in proposals.items()if uses(method,name))
                summary.add((*key,initial,method,count,values[method]))
            node.cap=values['mixed']
        after[n]=min(previous[n],sum(t.upper()for a,t in roots.items()if a[0]==n))
        print('threshold',n,len(nodes),points,previous[n]>after[n],flush=True)
    meter.finish()
    for stream in (summary,record,cert):stream.finish()
    return after
