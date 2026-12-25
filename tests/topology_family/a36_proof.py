"""Carry all signed caps and reconstruct the 915 old integer prices at rank 1303."""
from argparse import ArgumentParser
from collections import Counter
from functools import lru_cache
from pathlib import Path
from time import process_time_ns
from unittest.mock import patch

from a19_repack import check, parse, pin, records
from a19_repack_rows import terms
from a27_soft import Layers
from a28_cut_branch import Memory,stream
from a28_cut_support import Support
from a28_reprice import Results,key
from a30_read import aligned
from a31_frontier import model,SEED,POINT
from a32_frontier import restore,BUDGET as OLD
from a32_join import A31
from a33_data import A32,transferred
from a33_frontier import resume
from a33_groups import saved
from a34_display import translate
from a35_data import incoming as earlier
from a35_seed import State,recipes,transferred_rows,verify_extras,BANK,TEST
from a36_transfer import inherited
from u29_exchange import A28
from u30_frontier import Cover,RESULT
import a33_groups
import a34_reserve
import a35_seed
import a35_signed

A35='larch3-A35-B35.uaa3dHT0/proof'
PANEL=(1303,2229,47,564,120,1406,1798,337,375,2021)
ADDRESS='rank box piece path'
START=ADDRESS+' old31 old32 oldboxes incoming additions displays rows new156 nodes pivots splits strict boxes terminal'
STAMP=ADDRESS+' cpu_ns'
ROOT=Path(__file__).resolve().parents[2]


def previous(data,name,archive,digest,parents):
    path=ROOT/'publication'/name/'d10-proof.sha256'
    pin(path,digest)
    for line in path.read_text().splitlines():
        h,f=line.split()
        pin(data/archive/f,h)
    old,kids=parents
    limits=list(records(data/archive/'limits.tsv'))
    domains=list(records(data/archive/'domains.tsv'))
    for t,b in zip(limits,old,strict=True):
        check((t['rank'],key(t),t['incoming'])==(b['rank'],key(b),b['effective'])
              and 0<=int(t['effective'])<=int(b['effective']),'different upper population')
    ranking=sorted((r for r in limits if int(r['effective'])),key=lambda r:(-int(r['effective']),key(r)))
    pos={r['rank']:str(j) for j,r in enumerate(ranking,1)}
    for q,r in zip(domains,(r for r in kids if r['rank'] in pos),strict=True):
        check(q==dict(r,position=pos[r['rank']]),'replaced signed child')
    check(set(pos)=={r['rank']for r in domains},'lost parent or child')
    return limits,domains,tuple(map(int,pos))


@lru_cache(maxsize=1)
def incoming(data):
    limits,domains,ranking=previous(data,'A35-B35',A35,
        '6244d55e05da4293f0ffc892e39398ed458664fd019e6f9ea39b54aac603a58a',earlier(data))
    check((len(limits),len(domains),len(ranking))==(2092,1747,1422)and ranking[:10]==PANEL,'A35 order')
    return limits,domains


def signed_setup(data,ranks,base,carry):
    limits,children=base
    inherited={}
    class Panel(a33_groups.Panel):
        def __init__(self,*args):
            super().__init__(*args)
            inherited.update(self.initial)
    with patch.object(a33_groups,'SOURCE',{**a33_groups.SOURCE,**carry}),\
         patch.multiple(a34_reserve,Panel=Panel,incoming=lambda _:base):
        a34_reserve.setup.cache_clear()
        p,cells,effort=a34_reserve.setup(data,ranks)
        a34_reserve.setup.cache_clear()
    for a,v in inherited.items():
        p.initial[a]=min(p.initial[a],v)
    check(all(sum(z for a,z in p.initial.items()if a[0]==n)>=p.limits[n]for n in ranks),
          'omitted caps')
    return p,cells,effort


def initialize(data):
    p,cells,effort=signed_setup(data,PANEL,incoming(data),{1303:('next',)})
    check([a[-1] for a,z in p.initial.items()if a[0]==1303 and z]==[1,4],'lost signed caps')
    check(Counter(int(q['rank']) for q in p.domains if int(q['rank'])in PANEL)==
          Counter({k:(2 if k in (564,120)else 1)for k in PANEL}),'missing siblings')
    return p,cells,effort


def displays(data):
    tests=recipes(data)
    for r in records(data/A35/'d10-displays.tsv'):
        if r['source']=='display':
            tests.append((int(r['rank']),int(r['site']),parse(r['marks'])))
    check(sum(i==156 for _,i,_ in tests)==2,'missing display')
    return tests


def restore1303(data,s,p,prior,index,bank,cover):
    n=1303
    prev,left=restore(data/A31,s,Support(s),p,prior,n,index,bank,cover)
    last,right=resume(data/A32/'next',s,p,prior,n,index,bank,cover,prev,OLD['next'])
    before=saved(data)[n]
    check((left,right,len(cover.stack))==(148,767,20)and cover.terminal is None
          and [a for a,_ in cover.stack]==before.pending and bank==before.bank,
          'different old stack')
    return left,right,len(cover.stack)


def build(root,data,mode,ranks=PANEL,base=incoming,source=A35,others=(),limit=63,
          new_displays=displays,restore_old=None):
    limits,_=base(data)
    keys={int(q['rank']):key(q)for q in limits}
    fit=mode=='fit'
    replay=not fit
    root.mkdir(exist_ok=True,parents=True)
    s=model(data)
    soft=Layers(297,{i:s.b.proof.cols[i-1]for i in s.b.copies})
    prior=Memory(data/A28/'cuts/first/memory.tsv',None)
    paid=transferred(data)
    verify_extras(s.b,transferred_rows(data))
    extra=inherited(s.b,data/source)
    receipts=[Results(root/(name+'.tsv'),header,replay)for name,header in
              [('seed-bank',BANK),('d10-display-tests',TEST),('d10-starts',START),('seed-visits',RESULT)]]
    bank_rows,tests,summary,visits=receipts
    timed=root/'seed-times.tsv'
    times=Results(timed,STAMP,False)if fit else iter(records(timed,STAMP.split()))
    prices,points=[stream(root/('seed-'+tag+'.tsv'),schema,fit)for tag,schema in
                   [('prices',SEED),('points',POINT)]]
    states={}
    for n in ranks:
        begin=process_time_ns()
        addr=n,*keys[n]
        s.setup(n)
        check(s.k==keys[n],'wrong parent')
        bank,labels,local=[],[],[]
        with patch.object(a35_seed,'recipes',new_displays):
            p,ix=a35_seed.make(data,n,soft,s,tests,lambda tag,row:local.append((tag,row)))
        cover=Cover(p)
        old=(0,0,0)
        if n==1303:
            old=restore1303(data,s,p,prior,ix,bank,cover)
        elif restore_old:
            old=restore_old(data,n,s,p,prior,ix,bank,cover)
        start=len(bank)
        labels.extend(['past']*start)
        for tag,cut in [*paid[n],*transferred_rows(data),*local,*extra,*others]:
            if cut not in bank:
                bank.append(cut)
                labels.append(tag)
                p.rows.append(translate(p,ix,s.c.need,cut))
        for tag,cut in zip(labels,bank,strict=True):
            bank_rows.add((*addr,tag,terms(dict(cut[0])),cut[1]))
        visit=cover.visit(s,p,prior,n,1,'seed',len(bank),fit,prices,points,limit)
        visits.add(visit)
        last=dict(zip(RESULT.split(),map(str,visit),strict=True))
        pending=[b for b,box in cover.stack]
        summary.add((*addr,*old,start,len(bank)-start,len(local),len(bank),labels.count('site156'),
                     *(last[k]for k in ('spent','pivots','splits','closed')),len(pending),last['point']))
        elapsed=process_time_ns()-begin
        print(n,old,len(bank),len(local),last['spent'],len(pending),last['point'],round(elapsed/1e9,2),flush=True)
        if fit:times.add((*addr,elapsed))
        else:
            t=next(times)
            aligned(t,ADDRESS,addr)
            check(int(t['cpu_ns'])>0,'unpaid model')
        p.frame=s
        states[n]=State(bank,labels,pending,last,(p,cover.stack,s.c.need,s.c.ban,s.b),cover)
    for r in receipts:r.finish()
    if replay:check(all(next(i,None)is None for i in (prices,points,times)),'unused old prices')
    else:times.finish()
    return states


def price(root,data,states,mode,ranks=PANEL,setup=initialize,steps=144):
    with patch.multiple(a35_signed,initialize=setup,PANEL=ranks,BUDGET=steps):
        return a35_signed.run(root,data,states,mode)


if __name__=='__main__':
    args=ArgumentParser()
    args.add_argument('dest',type=Path)
    args.add_argument('data',type=Path)
    args.add_argument('mode',choices=('fit','check','carry','seed'))
    a=args.parse_args()
    states=build(a.dest,a.data,'fit'if a.mode in ('seed','fit')else 'check')
    if a.mode!='seed':
        proof=price(a.dest,a.data,states,'check'if a.mode=='check'else 'fit')
        print('signed price',sum(proof[4].values()),flush=True)
