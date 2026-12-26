"""Independent application of the two residual disjunctions at score 628."""
from math import comb
from pathlib import Path
import subprocess as sp
from optimal import check
from a19_repack_rows import terms,parse_terms
from a38_vectors import offers
from u30_run import rows


def plans(data,raw):
    d=raw/'scores'
    for (name,row),r in zip(offers(data,raw),rows(d/'s38-sites-paid.tsv')[2:],strict=True):
        check((name,row['rank'],row['wave'])==(r['cohort'],r['rank'],r['wave']),'wrong order')
        yield name,row['rank'],row['wave'],parse_terms(row['physical']),int(r['possible'])
    points=rows(Path(__file__).with_name('a38_allocations.tsv'))
    for i,(point,r)in enumerate(zip(points,rows(d/'s38-sites-allocations.tsv'),strict=True)):
        check(r['index']==str(i) and r['score']==point['score'],'wrong allocation')
        if point['score']=='628':
            yield point['type'],i,'-',parse_terms(point['excess']),int(r['possible'])


def test(bank,data,raw,mode,tool,n,columns,publish):
    live=sorted(tuple(parse_terms(r['fixed']).items())for r in rows(raw/'scores/s38-sites-conditional.tsv')
                if r['arm']=='pairs'and r['excluded']=='0')
    check(len(live)==2,'missing obstruction')
    charges=[dict(x)for x in live]
    cols=[i for i in columns if bank.owner[i]==i]
    cohort=list(plans(data,raw))
    check(len(bank.rows)==6007 and len(cols)==129 and len(cohort)==156,'changed model')
    request=[f'{n+1} {len(cols)} {len(cohort)}']+[columns[i]for i in cols]
    for _,_,_,x,_ in cohort:
        check(253==sum(bank.copies[i]*v for i,v in x.items()) and
              all(sum(q*x.get(i,0)for i,q in a)>=b for a,b in bank.rows),'outside score-628 bank')
        request.append(' '.join(str(1+x.get(i,0))for i in cols))
    mask=raw/'symbolic/s38-facets.raw'
    text=sp.run([tool,mask],input='\n'.join(request)+'\n',text=True,stdout=sp.PIPE,check=True).stdout
    fees=[]
    counts=[]
    for k,line in zip((2,3,4),text.splitlines(),strict=True):
        dim,cases,tests,*failed=map(int,line.split())
        check(k==dim and cases==comb(len(cols),k) and tests>0 and
              len(failed)==len(cohort) and 0<=min(failed)<=max(failed)<=tests,'incomplete panel')
        fees.append(dict(dimension=k,selections=cases,prices=tests,plans=len(cohort),failed=sum(failed)))
        counts.append(failed)
    result=[]
    for i,((source,key,wave,x,passing),bad)in enumerate(zip(cohort,zip(*counts,strict=True),strict=True)):
        hits=[int(all(x.get(j,0)<=cap for j,cap in rule.items()))for rule in charges]
        accept=not any(bad) and not any(hits)
        check(accept==(passing==comb(len(columns),4)),'sparse and dense decisions differ')
        result.append(dict(source=source,rank=key,wave=wave,pair=bad[0],triple=bad[1],quartet=bad[2],
                           first=hits[0],second=hits[1],accept=int(accept),dense_rejections=comb(len(columns),4)-passing))
    for k in ('first','second'):
        check(any(r[k]and r['first']+r['second']==1 and r['pair']+r['triple']+r['quartet']==0
                  for r in result),'superfluous disjunction')
    publish(raw,mode,'guards',[dict(test=name,fixed=terms(d))for name,d in zip(('first','second'),charges,strict=True)])
    publish(raw,mode,'sparse-cost',fees)
    publish(raw,mode,'sparse',result)
