"""Audit forecast evaluation against a uniform choice within each sealed group."""
from collections import Counter
from fractions import Fraction
from itertools import combinations
from pathlib import Path
import sys
from a15_founder import check,table
from a19_repack import records

METHODS = ('first','last','shuffle','singles','names','parent','exterior','spectral')


def label(r):
    return -int(r['final_price']),int(r['final_count'])


def prefer(row,method):
    k = int(row['name'][1:])
    if method=='first':
        return -k
    if method=='last':
        return k
    if method=='names':
        return -int(row['reach_price']),int(row['reach'])
    if method=='singles':
        return -int(row['singles'])
    if method=='shuffle':
        return int(row['shuffle'])
    return float(row[method])


def panel(live,dest):
    def read(name):
        return list(records(live/('t28-live-'+name+'.tsv')))
    endpoints,forecast,selected = read('endpoints'),read('forecasts'),read('selected')
    offers = {(r['group'],r['name']):r for r in read('offers') if r['matched']=='1'}
    check(len(offers)==len(forecast)==31, 'incomplete candidate population')
    for f in forecast:
        count = int(offers[f['group'],f['name']]['count'])
        expected = (594*int(f['improving'])+int(f['neutral'])+int(f['near'])/16)/count
        check(float(format(expected,'.11g'))==float(f['exterior']), 'score-sensitive price')
    summary = []
    for arm in ('live','fixed','append','swap'):
        law = {0:Fraction(1)}
        results = {m:Counter() for m in METHODS}
        for g in map(str,range(10)):
            candidates = {r['name']:r for r in forecast if r['group']==g}
            values = {r['offer']:label(r) for r in endpoints if r['arm']==arm and r['group']==g}
            check(values.keys()==candidates.keys(),'different eligible choices')
            best = max(values.values())
            p = Fraction(sum(v==best for v in values.values()),len(values))
            law = {k:law.get(k,0)*(1-p)+law.get(k-1,0)*p for k in range(len(law)+1)}
            for method in METHODS:
                order = {k:prefer(r,method) for k,r in candidates.items()}
                winners = sorted(k for k in order if order[k]==max(order.values()))
                r, = [v for v in selected if v['group']==g and v['method']==method]
                check(winners[0]==r['chosen'] and len(winners)==int(r['ties']),'wrong decision')
                totals = results[method]
                chosen = values[winners[0]]
                totals['work'] += int(r['work'])
                totals['hit'] += chosen==best
                totals['ties'] += len(winners)>1
                totals['fractional'] += Fraction(sum(values[k]==best for k in winners),len(winners))
                totals['loss'] += best[0]-chosen[0]
                pairs = [(order[a]-order[b] if method!='names' else (order[a]>order[b])-(order[a]<order[b]),
                          1 if values[a]>values[b] else -1) for a,b in combinations(values,2) if values[a]!=values[b]]
                if pairs:
                    totals['informative'] += 1
                    totals['macro'] += Fraction(sum(2*(d*z>0)+(d==0) for d,z in pairs),2*len(pairs))
        check(sum(law.values())==1,'choice distribution')
        mu = sum(k*p for k,p in law.items())
        for method,d in results.items():
            tail = sum(p for k,p in law.items() if k>=d['hit'])
            summary.append((arm,method,d['hit'],d['fractional'],d['ties'],d['loss'],d['informative'],
                            d['macro']/d['informative'] if d['informative'] else '-',mu,tail,d['work']))
    table(dest/'t28-forecast-comparison.tsv',
          'arm method hits ties_averaged tied_groups lost_score informative macro uniform_mean uniform_tail work',
          summary)


if __name__=='__main__':
    panel(*(Path(w) for w in sys.argv[1:]))
