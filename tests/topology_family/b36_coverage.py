"""Intersections, independent marker expansion and non-overlapping radius-three starts."""
from collections import Counter
from pathlib import Path
import sys
from optimal import check
from b20_distance_report import records,one
from b28_distance_report import numbers
from b29_distance_report import table
from b30_distance_volume import contexts,split
from b32_distance_growth import size
from b36_distance import PREV,ANCHORS,PICKS,card
from b36_distance_report import steps,write,PUB


def union(out,source,prefix,picks,anchors,previous,saved,full,skip):
    now = table(out/'U-candidates.tsv')
    earlier = table(source/'U-candidates.tsv')
    order = picks+anchors
    first = len(picks)
    cuts = [now[i] for i in order]
    for i,c in zip(order,cuts,strict=True):
        check(all(c[k]==earlier[i][k]for k in ('inside','mask','exterior'))
              and c['full']>=earlier[i]['full'],'wrong initial suffix')
    common,hist = contexts(prefix,cuts)
    def names(k):
        return ','.join(str(i)for j,i in enumerate(order)if k>>j&1)or '-'
    delta = split(common,cuts)
    mask = (1<<first)-1
    visits = []
    increments = Counter()
    for k in sorted(hist.keys()|delta.keys()):
        check((k&mask&~1).bit_count()<=1,'two crossing marks')
        visits.append(dict(mask=k,states=names(k),contexts=common.get(k,0),visits=hist.get(k,0),
                           increment=delta[k]))
        increments[k&mask] += delta[k]
    base = [c['inside'] for c in cuts]
    target = [c['full'] for c in cuts]
    prior = [earlier[i]['full'] if i in anchors else now[i]['inside'] for i in order]
    pair = [now[i]['full'] if i in anchors+picks[:2] else now[i]['inside'] for i in order]
    overlap = records(out/'overlap.tsv')
    charges = records(out/'parents.tsv')
    installed = [numbers(r,'relation')for r in charges if r['relation']=='installed']
    rows = []
    for label in ('duo','batch'):
        values = base.copy()
        covered = size(common,base)
        plan = records(out/label/'active.tsv')
        for r in plan:
            j = len(rows)
            q = numbers(overlap[j],'stage')
            a = installed[j]
            i = int(r['state'])
            h = order.index(i)
            check(q['step']==j==a['step'] and overlap[j]['stage']==label+'-'+str(i)
                  and all(int(r[k])==q[k] for k in ('before','active_old','active_new','after','added'))
                  and size(common,values)==q['before'] and size(common,values,1<<h)==q['active_old']
                  and a['inside']==base[h] and a['full']==target[h]
                  and a['before']==q['active_old'] and a['after']==q['active_new']
                  and a['matched_products']>=a['new_products']>=a['parent_states']>=a['parent_spans']>0,
                  'lost old mark')
            values[h] = target[h]
            for k,limits in [('common_prior',prior),('common_duo',pair)]:
                check(size(common,list(map(min,values,limits)))==q[k],'incorrect overlap')
            check(size(common,values)==q['after'] and size(common,values,1<<h)==q['active_new']
                  and q['after']-q['before']==q['added']>0
                  and q['added']+covered-q['common_prior']==q['new_above_prior']>=0,
                  'lost expansion')
            if h<first:
                mixed = delta[1|(1<<h)] if h else 0
                check(q['exterior_growth']==mixed==q['added']-now[i]['gain'],'bad joint mark')
            covered = q['common_prior']
            rows.append(dict(step=j,branch=label,state=i,**{k:q[k] for k in q if k!='step'}))
        check(covered==previous['final']==size(common,prior),'missing previous main family')
    history = records(out/'history.tsv')
    check(set(saved)=={r['panel'] for r in history} and len(history)==len(saved),'lost old population')
    for r in history:
        p = saved[r['panel']]
        check(r['trees']==p['trees'] and r['common_prior']==p['common_final'] and
              (r['panel'] in skip or r['growth']=='0'),'uncounted historical intersection')
    old = previous['final']
    duo = size(common,pair)
    final = size(common,target)
    extra = final-old
    total = previous['trees']+extra
    check(final==sum(increments.values()) and duo==sum(increments[k] for k in range(4))
          and sum(r['new_above_prior'] for r in rows if r['branch']=='batch')==extra
          and 0<old<duo<final<=total<full and not previous['strict_at_radius_three'],'union')
    print('d10 three moves',total,'growth',extra/previous['trees'],flush=True)
    return dict(history=history,parents=charges,overlap=rows,visits=visits,
           increments=[dict(states=names(k),changes=k.bit_count(),trees=n)for k,n in sorted(increments.items())],
           union=[dict(trees=total,previous=previous['trees'],additional=extra,old_replaced=old,duo=duo,
            final=final,retained=total-final,uncertified_at_three=full-total,score=629,strict_at_radius_three=0)])


def incremental(out,anchors=ANCHORS):
    result = []
    for i in anchors:
        path = out/'batch'/str(i)
        for j,(r,t) in enumerate(zip(records(path/'delta.tsv'),records(path/'frontier.tsv'),strict=True)):
            v = numbers(r)
            check(v['best']==629 and v['direct']==1 and v['budget']==j==int(t['budget']) and
                  v['frontier']==int(t['frontier']) and v['previous']<=v['frontier'] and
                  v['cheaper']<=v['previous'] and v['changed_failed']<=v['failed'],'delta uncovered')
            cost = v['background']+v['below']+v['propagated']
            result.append(dict(state=i,full_cost=t['work'],incremental=cost,**v))
    check(len(result)==3*len(anchors),'missing frontier')
    return result


def summarize(out,data,dest):
    old = data/PREV/'distance'
    saved = {r['panel']:r for r in records(PUB/'d10-distance-history.tsv')}
    saved.update(A35=saved.pop('duo'),D35=saved.pop('batch'))
    prev = one(PUB/'d10-distance-union.tsv')
    results = union(out,old,old/'batch/37653-all.tsv',PICKS,ANCHORS,prev,saved,
                    int(card(data/PREV/'enrichment/full/restricted.tsv')),{'opt34','V34'})
    results['delta'] = incremental(out)
    write(dest,results)


if __name__=='__main__':
    summarize(*map(Path,sys.argv[1:]))
