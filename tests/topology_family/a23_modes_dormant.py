"""Secondary screen conditional on an observed child all-pairs point.

The ranking pass never opens prefix prices. The separate grade pass
retains negatives on all eligible first-prefix survivors.
"""
from collections import Counter, defaultdict
from hashlib import sha256
from pathlib import Path
from statistics import median
import sys
import numpy as np

from a19_repack import check, pin, records, table
from a19_repack_branch import ledger
from a21_modes import digest
from a21_modes_grade import sign
from a22_modes_grade import save
from a22_modes_paid import catalog, deficits
from a23_forecast import views
from a23_modes import WIDTH
from a23_modes_checks import validate
from a23_modes_grade import rows, panels

PLAN = '2e6938cfd59581fe8956e92e429b51eadea750dd34d66005d4e07776e1215b5e'
NULLS = tuple('random'+str(j) for j in range(15))
METRICS = 'available positives slots any hits weight'
OUTPUT = 'cohort parent box piece path method budget '+METRICS


def forecasts(allrows,pair,seed):
    pool = sorted(q for q in allrows if pair[q]<=0)
    if not pool:
        return {}
    values = defaultdict(dict)
    for q in pool:
        f = allrows[q]
        for name,field in (('original','original_deficit'),('matched','matched_deficit'),
                           ('energy','spectral'),('correction','residual'),('norm','orthogonal')):
            values[name][q] = f[field]
        values['novelty'][q] = 1-f['exposure']
        values['direct'][q] = f['direct']*(1-.8*f['exposure'])
        values['pairs'][q] = pair[q]
    # The denominator is common to every row and component. Addition
    # of ordinal ranks yields the same order as their normalized mean.
    order = {m:sorted(pool,key=lambda q:(-score[q],q)) for m,score in values.items()}
    rank = {m:{q:i for i,q in enumerate(seq)} for m,seq in order.items()}
    for m,fs in (('combined',('original','pairs','energy')),('ablate',('original','pairs'))):
        order[m] = sorted(pool,key=lambda q:(sum(rank[f][q] for f in fs),q))
    for name in NULLS:
        h = sha256((seed+' '+name).encode()).digest()[:8]
        rng = np.random.default_rng(int.from_bytes(h,'little'))
        order[name] = [pool[i] for i in rng.permutation(len(pool))]
    return {m:s[:WIDTH] for m,s in order.items()}


def build(data,run,out):
    old,_,banks,_ = validate(data,run,out)
    catalog_rows = catalog(data)
    scores = defaultdict(dict)
    for r in records(out/'features.tsv'):
        scores[int(r['parent'])][tuple(int(r[c]) for c in 'ijk')] = {key:float(v) for key,v in r.items()}
    ordered = []
    main,other,_ = views(old,ledger(run/'proof',14))
    for label,addresses,control in (('main',main,'control'),('siblings',other,'siblings')):
        controls = rows(run,control)
        check(controls.keys()==addresses.keys(),'incomplete child controls')
        for k,n in addresses.items():
            r = controls[k]
            if r['strict']=='1':
                continue
            pre = deficits(catalog_rows,{r['witness']:'pairs'},banks[n])['pairs']
            seed = '|'.join(map(str,(n,*k)))
            for m,seq in forecasts(scores[n],pre,seed).items():
                ordered.extend((label,n,*k,m,j,*q) for j,q in enumerate(seq,1))
    table(out/'dormant.tsv','cohort parent box piece path method rank i j k',ordered)
    save(out,run,'dormant',['dormant.tsv'],['proof/leaves-14.tsv','forecast/control-prices.tsv',
                                           'forecast/siblings-prices.tsv'])
    print('dormant',digest(out/'dormant.tsv'))


def grade(data,run,out):
    old,_,banks,menus = validate(data,run,out)
    catalog_rows = catalog(data)
    orders = defaultdict(lambda:defaultdict(list))
    for r in records(out/'dormant.tsv'):
        k = (int(r['box']),int(r['piece']),r['path'])
        a = orders[k][r['method']]
        check(int(r['rank'])==len(a)+1,'dormant rank')
        a.append(tuple(int(r[c]) for c in 'ijk'))
    raw,summary,tests = [],[],[]
    results = defaultdict(lambda:defaultdict(dict))
    for scope,n,k,pair,first in panels(run,out,old,banks,menus):
        if first['strict']=='1':
            continue
        pre = deficits(catalog_rows,{pair['witness']:'pairs'},banks[n])['pairs']
        post = deficits(catalog_rows,{first['witness']:'first'},banks[n])['first']
        pool = {q for q,d in pre.items() if d<=0}-set(menus[n,'matched'][:WIDTH])
        check(bool(pool)==(k in orders),'incomplete dormant cohort')
        for m,seq in orders.get(k,{}).items():
            check(len(seq)==len(set(seq))==min(16,len(pool)) and set(seq)<=pool,'wrong dormant set')
            for size in (4,16):
                subset = seq[:size]
                hits = [post[q] for q in subset if post[q]>0]
                v = Counter(available=len(pool),positives=sum(post[q]>0 for q in pool),
                            slots=len(subset),any=int(bool(hits)),hits=len(hits),weight=sum(hits))
                results[scope,size][k][m] = v
                raw.append((scope,n,*k,m,size,*(v[c] for c in METRICS.split())))
    for (scope,size),cases in results.items():
        total = {m:sum((case[m] for case in cases.values()),Counter()) for m in next(iter(cases.values()))}
        for m,s in total.items():
            summary.append((scope,size,m,len(cases),*(s[c] for c in METRICS.split())))
        for m,baseline in (('combined','ablate'),('energy','direct'),('energy','pairs'),('correction','direct')):
            for metric in ('hits','any','weight'):
                diffs = {k:v[m][metric]-v[baseline][metric] for k,v in cases.items()}
                boxes = Counter()
                for k,v in diffs.items():
                    boxes[k[0]] += v
                nulls = [total[j][metric] for j in NULLS]
                tests.append((scope,size,m,baseline,metric,total[m][metric],total[baseline][metric],
                              *sign(diffs.values()),*sign(boxes.values()),min(nulls),median(nulls),max(nulls)))
    table(out/'dormant-cases.tsv',OUTPUT,raw)
    table(out/'d10-modes-dormant.tsv','cohort budget method addresses '+METRICS,summary)
    table(out/'d10-modes-dormant-tests.tsv','cohort budget method baseline metric value control wins '
          'losses ties sign_p boxes_w boxes_l boxes_t box_sign_p random_min random_median random_max',tests)
    save(out,run,'dormant-grade',['dormant.sha256','dormant-cases.tsv','d10-modes-dormant.tsv',
                                  'd10-modes-dormant-tests.tsv'],
         ['forecast/first-prices.tsv','forecast/siblings-first-prices.tsv'])


if __name__ == '__main__':
    pin(Path(__file__).with_name('a23_modes_dormant.txt'),PLAN)
    {'build':build,'grade':grade}[sys.argv[1]](*map(Path,sys.argv[2:]))
