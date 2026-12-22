"""Measure future violations separately from exact d10 policy outcomes."""
from collections import Counter, defaultdict
from itertools import groupby
from pathlib import Path
from statistics import median
import sys

from a19_repack import check, records, table
from a19_repack_branch import ledger
from a21_forecast_oracle import FIELDS
from a21_modes_grade import sign
from a22_modes import location
from a22_modes_grade import save
from a22_modes_paid import catalog, deficits
from a23_forecast import views
from a23_modes import EXTRA, METHODS, NULL_NAMES, WIDTH
from a23_modes_checks import validate


def rows(run,tag):
    seq = list(records(run/'forecast'/(tag+'-prices.tsv'),FIELDS.split()))
    result = {location(r):r for r in seq}
    check(len(seq)==len(result),'duplicate address')
    return result


def panels(run,out,old,banks,menus):
    main,siblings,_ = views(old,ledger(run/'proof',14))
    for label,addresses,control,first in (('main',main,'control','first'),
                                         ('siblings',siblings,'siblings','siblings-first')):
        controls,heads = rows(run,control),rows(run,first)
        check(controls.keys()==addresses.keys() and
              heads.keys()=={k for k in addresses if controls[k]['strict']=='0'},'wrong control addresses')
        for k,r in heads.items():
            n = addresses[k]
            check(int(r['parent'])==n==int(controls[k]['parent']), 'wrong lineage')
            yield label,n,k,controls[k],r


def hit(seq,ref,reference,weights,earlier):
    chosen = set(seq)
    positive = {q for q in chosen if weights[q]>0}
    outside = positive-reference
    gained,lost = chosen-ref,ref-chosen
    return Counter(offers=len(seq),any=int(bool(positive)),hits=len(positive),
                   activated=sum(earlier[q]<=0 for q in positive),
                   sum=sum(weights[q] for q in positive),
                   peak=max((weights[q] for q in positive),default=0),
                   outside=len(outside),outside_any=int(bool(outside)),
                   swaps=len(gained),extra=sum(weights[q]>0 for q in gained),
                   lost=sum(weights[q]>0 for q in lost))


def concordance(pairs):
    """Twice the favorable + tied pair counts, and twice the available comparisons."""
    total,pos,neg = 0,0,0
    for _,g in groupby(sorted(pairs),key=lambda p:p[0]):
        classes = Counter(y for _,y in g)
        total += classes[1]*(neg*2+classes[0])
        pos += classes[1]
        neg += classes[0]
    return total,2*pos*neg


def auc_scores(features,pre,post):
    order = sorted(features,key=lambda q:(-features[q]['direct']*(1-.8*features[q]['exposure']),q))
    bands = max(1,len(order)//64)
    size,extra = divmod(len(order),bands)
    offset = 0
    for j in range(bands):
        end = offset+size+(j<extra)
        buff = defaultdict(list)
        for q in order[offset:end]:
            r = features[q]
            d = r['direct']*(1-.8*r['exposure'])
            y = int(post[q]>0)
            for name,v in (('original',r['original_deficit']),('matched',r['matched_deficit']),
                           ('direct',d),('modes',d*(1+.25*r['residual'])),
                           ('correction',r['residual']),('energy',r['spectral']),
                           ('orthogonal',r['orthogonal']),('novelty',1-r['exposure']),
                           ('child_pairs',pre[q])):
                buff['all',name].append((v,y))
                if pre[q]<=0:
                    buff['new',name].append((v,y))
        for (cohort,name),pairs in buff.items():
            yield cohort,name,concordance(pairs)
        offset=end


METRICS = 'offers any hits activated sum peak outside outside_any swaps extra lost'


def summarize(out,panels,changes,auc):
    summary,tests,metrics = [],[],[]
    for (cohort,stage),cases in panels.items():
        for name in next(iter(cases.values())):
            totals = sum((dict_variant[name] for dict_variant in cases.values()),Counter())
            summary.append((cohort,stage,name,len(cases),*(totals[k] for k in METRICS.split())))
        for key in ('hits','any','sum','peak','outside','activated'):
            def count(method):
                return sum(v[method][key] for v in cases.values())
            direct,modes = count('residual-direct'),count('residual-modes')
            diffs = {k:v['residual-modes'][key]-v['residual-direct'][key] for k,v in cases.items()}
            groups = Counter()
            for k,v in diffs.items():
                groups[k[0]] += v
            nulls = [count(name) for name in NULL_NAMES]
            tests.append((cohort,stage,key,direct,modes,*sign(diffs.values()),*sign(groups.values()),
                          min(nulls),median(nulls),max(nulls),sum(v>=modes for v in nulls),len(nulls)))
    for (cohort,part,name),groups in sorted(auc.items()):
        valid = [(s,n) for s,n in groups.values() if n]
        total = sum(v[1] for v in valid)
        if total:
            metrics.append((cohort,part,name,len(valid),total//2,f'{sum(s for s,n in valid)/total:.8g}',
                            f'{sum(s/n for s,n in valid)/len(valid):.8g}',*sign([2*s-n for s,n in valid])))
    table(out/'d10-modes-impact.tsv','cohort stage method addresses '+METRICS,summary)
    table(out/'d10-modes-contrasts.tsv','cohort stage metric direct modes wins losses ties sign_p '
          'boxes_w boxes_l boxes_t box_sign_p shuffle_min shuffle_median shuffle_max shuffle_ge shuffles',tests)
    table(out/'d10-modes-changes.tsv','cohort parent box piece path bank prefix first_strict '
          'initial total remained gained lost activated_weight final_weight',changes)
    table(out/'d10-modes-auc.tsv','cohort target score addresses pairs pooled_auc mean_address_auc '
          'above below equal sign_p',metrics)


def grade(data,run,out):
    old,_,banks,menus = validate(data,run,out)
    catalog_rows = catalog(data)
    scores = defaultdict(dict)
    for r in records(out/'features.tsv'):
        scores[int(r['parent'])][tuple(int(r[c]) for c in 'ijk')] = {key:float(v) for key,v in r.items()}
    effects,changes = defaultdict(dict),[]
    auc = defaultdict(lambda:defaultdict(lambda:[0,0]))
    for label,n,k,pair,first in panels(run,out,old,banks,menus):
        prefix = menus[n,'matched'][:WIDTH]
        reference = set(menus[n,'direct']) | set(menus[n,'matched'])
        pre = deficits(catalog_rows,{pair['witness']:'pairs'},banks[n])['pairs']
        post = None
        if first['strict']=='0':
            post = deficits(catalog_rows,{first['witness']:'first'},banks[n])['first']
            check(all(post[q]<=0 for q in prefix),'prefix violates itself')
        before = {q for q,d in pre.items() if d>0}
        if post is not None:
            current = {q for q,d in post.items() if d>0}
            fields = (len(current),len(current&before),len(current-before),len(before-current),
                      sum(post[q] for q in current-before),sum(post[q] for q in current))
            for part,name,(s,t) in auc_scores(scores[n],pre,post):
                item = auc[label,part,name][k]
                item[0] += s
                item[1] += t
        else:
            fields = ('-',)*6
        changes.append((label,n,*k,len(banks[n]),len(prefix),first['strict'],len(before),*fields))
        for stage,point,offset,methods in (('pairs',pre,0,(*METHODS,*EXTRA)),
                                         ('first',post,len(prefix),('matched',*METHODS[5:],*EXTRA))):
            if point is None:
                continue
            base = set(menus[n,'residual-direct'][offset:])
            effects[label,stage][k] = {m:hit(menus[n,m][offset:],base,reference,point,pre) for m in methods}
    summarize(out,effects,changes,auc)
    inputs = ['proof/leaves-14.tsv']+['forecast/'+name+'-prices.tsv' for name in ('control','first','siblings','siblings-first')]
    save(out,run,'responses',['d10-modes-'+name+'.tsv' for name in ('impact','contrasts','changes','auc')],inputs)


if __name__ == '__main__':
    grade(*map(Path,sys.argv[1:]))
