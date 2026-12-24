"""Audit pricing contributions, old intersections and reopened alternatives."""
from collections import defaultdict
from fractions import Fraction
from itertools import combinations

from b20_distance_report import check, one, records
from b24_distance_report import digest
from b28_distance_report import numbers
from b29_distance_report import table, multiplicity
from b30_distance_volume import contexts, split
from b31_distance_report import active
from b32_distance_growth import size
from b33_distance_cross import ALIASES, ANCHORS, LATER, RIGHT, prepare
from b33_distance_order import orders

IDS = RIGHT+ALIASES+ANCHORS


def stages(out,src):
    prior = table(src/'H-candidates.tsv')
    fresh = table(out/'K-candidates.tsv')
    steps = active(out/'batch')
    for j,(i,r) in enumerate(zip(IDS,steps,strict=True)):
        c,d = fresh[i],prior[i]
        check(all(r[k]==c[k] for k in ('tips','image','state','mask'))
              and all(c[k]==d[k] for k in ('mask','inside','exterior'))
              and (c['full']==d['full'] if j<6 else c['full']>d['full'])
              and (not j or steps[j-1]['after']==r['before'])
              and r['active_new']-r['active_old']==r['added']==r['after']-r['before']>0
              and r['active_new']*c['inside']==r['active_old']*c['full'], 'invalid stage or donor')
        if j<6:
            for tag in ('old','new'):
                check(digest(src/f'next/{i}/{i}-{tag}.tsv')==digest(out/f'batch/{i}-{tag}.tsv'),
                      'old probe changed')
    check(digest(out/'projection/priced.tsv')==digest(out/'batch/31926-all.tsv'),'different joint build')
    return steps


def marked(out,src,steps):
    current = table(out/'K-candidates.tsv')
    previous = table(src/'H-candidates.tsv')
    cuts = [current[i] for i in IDS]
    path = src/'batch/28502-all.tsv'
    common,hist = contexts(path,cuts)
    check(all((k&63).bit_count()<=1 and ((k>>6)&15).bit_count()<=1 for k in hist), 'duplicate marked hole')
    delta = split(common,cuts)
    live = [c['inside'] for c in cuts]
    held = live.copy()
    prior = live.copy()
    nine = live.copy()
    predicted = []
    for j,(i,v) in enumerate(zip(IDS,steps,strict=True)):
        check(size(common,live)==v['before'] and size(common,live,1<<j)==v['active_old'],'wrong active source')
        live[j]=current[i]['full']
        held[j]=previous[i]['full']
        if j>=10:
            prior[j]=previous[i]['full']
        if j<5 or j>=10:
            nine[j]=previous[i]['full']
        check(size(common,live)==v['after'] and size(common,live,1<<j)==v['active_new'],'wrong active replacement')
        predicted.append(dict(step=j,common_B31=size(common,held),common_D=size(common,prior),
                              common_E=size(common,held),common_nine=size(common,nine)))
    panel = [c['full'] if c['state'] in ANCHORS else c['inside'] for c in cuts]
    base = size(common,panel)
    costs = {v['state']:v for v in map(numbers,records(out/'K-costs.tsv'))}
    for j,i in enumerate(IDS[:10]):
        c = costs[i]
        changed = panel.copy()
        changed[j]=cuts[j]['full']
        check(c['anchor_total']==base and c['added_last']==size(common,changed)-base and
              c['first']<=steps[j]['exterior']<=c['last'], 'wrong anchored cost or gain')
    mixed = defaultdict(int)
    names = lambda k: ','.join(str(i) for j,i in enumerate(IDS) if k>>j & 1) or '-'
    visits = []
    for k in sorted(hist.keys()|delta.keys()):
        visits.append(dict(mask=k,states=names(k),contexts=common.get(k,0),visits=hist.get(k,0),increment=delta[k]))
        mixed[k&1023]+=delta[k]
    check(mixed[0]==base and sum(mixed.values())==steps[-1]['after'],'wrong marginal partition')
    result = dict(predicted=predicted,visits=visits,
                  increments=[dict(states=names(k),changes=k.bit_count(),trees=n) for k,n in sorted(mixed.items())])
    return result,cuts,hist


def menus(out,src,steps,old):
    result = defaultdict(list)
    for label,anchors,path in [('K',ANCHORS,src/'batch/28502-all.tsv'),('V',LATER,out/'batch/21933-all.tsv')]:
        menu = table(out/f'{label}-candidates.tsv')
        costs = list(map(numbers,records(out/f'{label}-costs.tsv')))
        prices = {c['state']:c for c in costs}
        masks = [menu[i]['mask'] for i in anchors]
        check(all(not x&y for x,y in combinations(masks,2)), 'overlapping anchors')
        counts = multiplicity(path)
        check(prices.keys()=={i for i,v in menu.items() if not sum(masks)&v['mask']}
              and len(prices)==len(costs), 'incomplete menu')
        for i,c in prices.items():
            v=menu[i]
            check(c['image']==v['image'] and c['tips']==v['tips'] and c['multiplicity']==counts[v['mask']]
                  and 0<c['first']<=c['last'] and c['after']>=c['before']==v['exterior']
                  and c['added_last']==(v['full']-v['inside'])*c['after'] and c['added_first']==v['gain'],
                  'incorrect conditional charge')
        ranked = sorted(prices,key=lambda i:(-Fraction(prices[i]['added_last'],prices[i]['first']),i))
        by_gain = sorted(prices,key=lambda i:(-prices[i]['added_last'],i))
        result['screen'].append(dict(source=label,positive=len(menu),disjoint=len(prices),
            spans=len({menu[i]['mask'] for i in prices}),images=len({r['image'] for r in costs}),
            anchor_total=costs[0]['anchor_total']))
        for j,i in enumerate(ranked):
            if j<12 or (i in IDS[:10] if label=='K' else i in (29645,33903)):
                result['costs'].append(dict(source=label,rank=j+1,gain_rank=by_gain.index(i)+1,**prices[i]))
        decisions = prepare(out,src,label,True)
        for key,rows in decisions.items():
            result[key].extend(rows)
        expected = {v['panel']:v for v in decisions['crossing']}
        actual = records(out/f'{label}-projection.tsv')
        check([v['panel'] for v in actual]==sorted(expected),'missing joint projection')
        for row in actual:
            name=row['panel']
            q = numbers(row,'panel')
            p = expected[name]
            check(q['trees']==p['trees'] and q['states']==3+p['left_states']+p['right_states']
                  and q['states']>=q['images']>=3 and q['common_D']==old['D']
                  and old['D']<=q['common_nine']<=q['common_fixed']<=q['common_B31']<=q['trees']
                  and q['common_E']<=q['common_B31'], 'wrong named projection')
            if label=='V' or name=='priced':
                check(q['common_final']==steps[-1]['after'] and q['common_E']==old['E']
                      and q['common_nine']==old['nine'], 'missing priced starts')
                if name=='mapped':
                    check(q['common_fixed']==old['fixed'], 'missing B32 fixed-menu optimum')
            elif name!='K-optimum':
                target={'anchors':'D','five':'nine','six':None}[name]
                check(q['common_final']==q['trees'] and (not target or q['common_E']==old[target]),
                      'wrong priced subfamily')
            result['projection'].append(dict(panel=name,**q,
                missing_from_final=q['trees']-q['common_final'],
                lost_from_final=steps[-1]['after']-q['common_final']))
    return result


def growth(out,src,root,steps):
    panels = {v['panel']:int(v['trees']) for v in records(out/'history.tsv')}
    result,cuts,hist = marked(out,src,steps)
    result.update(menus(out,src,steps,panels))
    result.update(orders(out,src/'batch/28502-all.tsv',root/'larch3-A32-B32.KvjqtxmH/enrichment/full/restricted.tsv',
                         steps,hist))
    return result
