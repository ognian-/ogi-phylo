"""Post-hoc control of the matched-parent ranking using A21's exact nulls.

Regenerate those unreported ranking ablations only after the two live
matched methods are fixed. Require exact identity of the measured
orders and opportunities with the earlier all-pairs diagnostic.
"""
from collections import Counter, defaultdict
from pathlib import Path
from statistics import median
import sys

from a19_repack import check, records, table
from a19_repack_rows import Bank, Conditions
from a20_crossprice import Atlas
from a20_separate import UNIT, verify_primal
from a21_modes import METHODS, Supports, rank
from a21_modes_grade import ALL, NULLS_LIST, row_gaps, selective, sign
from a22_modes import location
from a22_modes_grade import read_orders, save, validate
from a22_modes_paid import bank


def audit(data,run,out):
    old,parents,_,_,_ = validate(data,run,out)
    problem = Atlas(Bank(data))
    supports = Supports(problem)
    expected = read_orders(out/'matched-order.tsv')
    matched = bank(out/'matched-bank.tsv')
    target = bank(out/'child-bank.tsv')
    eligible = {int(r['parent']) for r in records(run/'forecast/control.tsv') if r['strict']=='0'}
    metrics, outlier = defaultdict(dict), []
    for r in records(run/'forecast/parent-pairs.tsv'):
        p, k = int(r['parent']),location(r)
        if p not in eligible:
            continue
        check(k==parents[p-1] and r['strict']=='0','matched parent')
        cond = Conditions(problem.b,*old[k][:2])
        cond.strengthen()
        point = verify_primal(problem.b,cond,r['witness'])
        gap = row_gaps(problem,point)
        proposals, detail = rank(supports,cond,point,p)
        verify = {row[1:4]:UNIT-sum(gap[j] for j in row[1:4]) for row in detail}
        check(verify==matched[p] and all(proposals[m]==expected[p,m] for m in METHODS),'changed matched ranking')
        rebuilt = {(p,m):seq for m,seq in proposals.items()}
        for budget in (8,32):
            result = selective(rebuilt,p,budget,target[p])
            metrics[budget][p] = result
            outlier.append([p,k[0],budget,result['direct']['hits'],result['modes']['hits'],
                            result['direct']['total'],result['modes']['total']])
        if len(metrics[32])%10==0:
            print('regenerated',len(metrics[32]),flush=True)
    stats, contrasts = [],[]
    for budget,current in sorted(metrics.items()):
        check(set(current)==eligible,'incomplete matched panel')
        def total(method,field):
            return sum(r[method][field] for r in current.values())
        for method in ALL:
            stats.append([budget,method,*(total(method,f) for f in
                          ('offers','hits','total','peak','any','swaps','extra','lost'))])
        for key in ('hits','total','peak','any'):
            b, delta = Counter(), []
            for p,r in current.items():
                diff = r['modes'][key]-r['direct'][key]
                b[parents[p-1][0]] += diff
                delta.append(diff)
            nulls = [total(n,key) for n in NULLS_LIST]
            val = total('modes',key)
            contrasts.append([budget,key,total('direct',key),val,*sign(delta),*sign(b.values()),
                              min(nulls),median(nulls),max(nulls),sum(x>=val for x in nulls),len(nulls)])
    table(out/'d10-modes-calibration.tsv','budget method offers hits deficit peak_sum any swaps extra lost',stats)
    table(out/'d10-modes-contrast.tsv','budget metric direct modes won lost tied p boxes_won boxes_lost boxes_tied '
          'box_p shuffle_min shuffle_median shuffle_max shuffle_ge shuffles',contrasts)
    table(out/'d10-modes-changes.tsv','parent box budget direct modes direct_deficit modes_deficit',outlier)
    save(out,run,'calibration',['matched.sha256','results.sha256','d10-modes-calibration.tsv',
         'd10-modes-contrast.tsv','d10-modes-changes.tsv'],['forecast/parent-pairs.tsv','forecast/control.tsv'])


if __name__ == '__main__':
    audit(*map(Path,sys.argv[1:]))
