"""Audit signed forecasts, separate address and box effects, and collect work."""
from collections import Counter, defaultdict
from pathlib import Path
from statistics import median
import sys

from a19_repack import check, pin, records, table
from a21_modes import digest
from a21_modes_grade import sign
from a22_modes import location
from a24_modes import BASE, METHODS, NULLS, BUDGETS
from a24_modes_exact import checkseal

TAG='d10-modes-'


def summarize(root):
    groups=defaultdict(lambda:defaultdict(dict))
    columns='offered candidates positives hits deficit steps'.split()
    boxes={}
    for r in records(root/'effects.tsv'):
        n=int(r['case'])
        boxes[n]=int(r['box'])
        method=r['method']
        row={k:int(r[k]) for k in columns}
        row['any']=int(row['hits']>0)
        row['ceiling']=min(row['offered'],row['positives'])
        row['eligible']=int(row['positives']>0)
        groups[r['pool'],int(r['budget'])][n][method]=row
    values,comparisons=[],[]
    check(len(groups)==2*len(BUDGETS),'unrecognized horizon')
    for (pool,budget),cases in sorted(groups.items()):
        check(len(cases)==80 and all(tuple(x)==METHODS for x in cases.values()),'missing ranked comparison')
        totals={m:sum((Counter(v[m]) for v in cases.values()),Counter()) for m in METHODS}
        for m,v in totals.items():
            values.append((pool,budget,m,*(v[k] for k in [*columns,'any','eligible','ceiling'])))
        for baseline in ('deficit','density','marginal'):
            for field in ('hits','any','deficit'):
                delta={n:v['spectral'][field]-v[baseline][field] for n,v in cases.items()}
                cluster=Counter()
                for n,d in delta.items():
                    cluster[boxes[n]]+=d
                nulls=[totals[m][field] for m in NULLS]
                spectral=totals['spectral'][field]
                comparisons.append((pool,budget,field,baseline,totals[baseline][field],spectral,
                                    *sign(delta.values()),*sign(cluster.values()),min(nulls),median(nulls),max(nulls),
                                    sum(t>=spectral for t in nulls)))
    table(root/(TAG+'forecast.tsv'),'pool budget method offered candidates positives hits deficit steps any '
          'eligible ceiling',values)
    table(root/(TAG+'comparison.tsv'),'pool budget metric baseline base spectral wins losses ties sign_p '
          'box_win box_loss box_tie box_p random_min random_median random_max random_ge',comparisons)


def main(data,root):
    checkseal(root)
    summarize(root)
    fields='events options remain edges prefixes possible cover obvious star unresolved probes products contractions'
    target='quads three2 four2 four3 tests steps strong_tests strong_steps extensions'
    rows=[]
    for a,b in zip(records(root/'work.tsv'),records(root/'exact.tsv'),strict=True):
        n=int(a['case'])
        check(a['case']==b['case'] and a['star']==b['star'],'nonreproducible index')
        pin(root/'charges'/f'{n}.tsv',b['digest'])
        pin(root/'forecasts'/f'{n}.z',a['digest'])
        rows.append([a[x] for x in (BASE+' '+fields).split()]+[b[x] for x in target.split()])
    table(root/(TAG+'work.tsv'),BASE+' '+fields+' '+target,rows)
    certified={location(r) for r in records(root/(TAG+'closures.tsv')) if r['strict']=='1'}
    check(sorted(certified)==[location(r) for r in records(root/'excluded.tsv')],'wrong assembly')
    artifacts=['inputs.tsv','seal.sha256','lock.tsv','work.tsv','exact.tsv','effects.tsv','prices.tsv','excluded.tsv']
    artifacts.extend(TAG+x+'.tsv' for x in ('work','forecast','comparison','closures'))
    with (root/'report.sha256').open('w') as stream:
        for path in artifacts:
            print(digest(root/path),' '+path,file=stream)
    print('report',digest(root/'report.sha256'))


if __name__=='__main__':
    main(*map(Path,sys.argv[1:]))
