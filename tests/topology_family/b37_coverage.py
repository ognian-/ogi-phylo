"""Fresh products on the prior three-move panel and the full two-move population."""
import sys
from pathlib import Path
from unittest.mock import patch
from b36_overlap import audit,history
from b36_coverage import records,one,union,incremental,table
import b36_coverage
from b36_distance_report import steps,proofs,write
from b36_radius import radius_two
from b37_distance import A36,PUB,card,inputs,PICKS,ANCHORS,ORIGIN
from optimal import check

PRIOR=(1880,10814,41272)


def portfolio(data,prev,number,origin,previous,panels):
    prior=PUB/f'A{number-1}-B{number-1}'
    old=data/prev/'distance'
    saved={r['panel']:r for r in records(prior/'d10-distance-history.tsv')}
    last=one(prior/'d10-distance-union.tsv')
    earlier=old/'batch'/f'{previous[-1]}-all.tsv'
    for k,j in [('duo','A'),('batch','D')]:
        name=j+str(number-1)
        path=old/k/f'{previous[-1]}-all.tsv'
        v=card(path)
        check(int(v)==last['duo' if k=='duo' else 'final'],'incomplete previous panel')
        saved[name]=dict(trees=v,common_final=v)
        panels.append((name,path))
    return old,prior,earlier,last,panels,saved


def work(out,data,dest,mode,number,prev,origin,picks,anchors,previous,panels):
    old,prior,earlier,last,panels,saved=portfolio(data,prev,number,origin,previous,panels)
    if mode=='audit':
        audit(out,data,*inputs(data,number,prev,origin,picks,anchors),earlier,panels,anchors)
    elif mode=='proofs':
        write(dest,proofs(out,data,steps(out,picks,anchors),old,anchors,previous))
    elif mode=='two':
        write(dest,radius_two(out,prior,f'b{number-1}-enrich-result.tsv'))
    elif mode=='union':
        def names(file):
            if file!=old/'U-candidates.tsv':
                return table(file)
            # V is an unpriced proposal on the old prefix, refreshed to
            # the next inventory. Only U's older anchor counts were paid.
            earlier=table(file)
            quotes=table(old/'V-candidates.tsv')
            for i,j in zip(anchors,previous,strict=True):
                x,y=quotes[i],earlier[j]
                check(all(x[k]==y[k]for k in ('mask','inside')) and
                      x['full']>=y['full'],'anchor changed name')
                x['full']=y['full']
            return quotes
        with patch.object(b36_coverage,'table',names):
            results=union(out,old,old/f'batch/{origin}-all.tsv',picks,anchors,last,saved,
                int(card(data/prev/'enrichment/full/restricted.tsv')),{'opt34','V34'})
        results['delta']=incremental(out,anchors)
        write(dest,results)
    else:
        raise ValueError(mode)


if __name__=='__main__':
    out,data,dest=map(Path,sys.argv[1:4])
    work(out,data,dest,sys.argv[4],37,A36,ORIGIN,PICKS,ANCHORS,PRIOR,list(history(data)))
