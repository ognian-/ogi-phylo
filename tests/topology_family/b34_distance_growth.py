"""Independent marked intersections, historical restrictions and costs."""
from collections import Counter,defaultdict
from itertools import combinations
from math import factorial
from pathlib import Path

from b20_distance_report import check, records, one
from b24_distance_report import digest
from b28_distance_report import numbers
from b29_distance_report import table, multiplicity
from b30_distance_volume import contexts, split
from b31_distance_report import active
from b32_distance_growth import size
from b33_distance_order import imports, source_graph, retired
from b34_distance_screen import RIGHT, ANCHORS, prepare

PREV=Path(__file__).resolve().parents[2]/'publication/A33-B33'
PAIR=(33903,29645)+ANCHORS['V']
BATCH=(29645,)+RIGHT+ANCHORS['V']


def stages(out,src):
    previous = table(src/'V-candidates.tsv')
    current = table(out/'V-candidates.tsv')
    steps = []
    for label,order in [('pair',PAIR),('batch',BATCH)]:
        entry = None
        for i,r in zip(order,active(out/label),strict=True):
            c,d=current[i],previous[i]
            check(r['state']==i and all(r[k]==c[k] for k in ('tips','image','mask'))
                  and all(c[k]==d[k] for k in ('mask','inside','exterior'))
                  and (c['full']==d['full'] if i in RIGHT else c['full']>d['full'])
                  and (entry is None or entry==r['before'])
                  and r['active_new']-r['active_old']==r['added']==r['after']-r['before']>0
                  and r['active_new']*c['inside']==r['active_old']*c['full'], 'invalid stage or donor')
            entry = r['after']
            steps.append(dict(branch=label,**r))
    def equal(a,b):
        check(digest(a)==digest(b), 'unexpected difference between active grammars')
    for i in (33903,29645):
        for tag in ('old','new','all'):
            equal(out/f'flip/{i}-{tag}.tsv',out/f'batch/{i}-{tag}.tsv')
    equal(out/'pair/29645-all.tsv',out/'batch/33903-all.tsv')
    for side in ('old','new'):
        equal(src/f'next/33903-{side}.tsv',out/f'pair/33903-{side}.tsv')
    equal(src/'next/29645-old.tsv',out/'batch/29645-old.tsv')
    check(all(all(r[k]==s[k] for k in r)
              for r,s in zip(active(out/'flip'),steps[5:7],strict=True)), 'different reverse order')
    return steps


def marked(out,src,steps):
    current = table(out/'V-candidates.tsv')
    previous = table(src/'V-candidates.tsv')
    cuts = [current[i] for i in BATCH]
    path = src/'batch/21933-all.tsv'
    common,hist = contexts(path,cuts)
    check(all((k&510).bit_count()<=1 for k in hist), 'two right states on one tree')
    delta = split(common,cuts)
    original = [c['inside'] for c in cuts]
    prior = [previous[i]['full'] for i in BATCH]
    full = [current[i]['full'] for i in BATCH]
    panels = dict(D=[prior[j] if i in ANCHORS['V'] else original[j] for j,i in enumerate(BATCH)],
                  E=[prior[j] if i in PAIR else original[j] for j,i in enumerate(BATCH)],
                  L=prior, B32=prior,
                  pair=[full[j] if i in PAIR else original[j] for j,i in enumerate(BATCH)])
    predicted = []
    for j,s in enumerate(steps):
        if j in (0,5):
            live = original.copy()
        q = BATCH.index(s['state'])
        check(size(common,live)==s['before'] and size(common,live,1<<q)==s['active_old'],'wrong active source')
        live[q] = full[q]
        check(size(common,live)==s['after'] and size(common,live,1<<q)==s['active_new'],'wrong active replacement')
        predicted.append(dict(step=j,**{'common_'+k:size(common,list(map(min,live,v))) for k,v in panels.items()}))
    visits = []
    inc = Counter()
    def names(k):
        return ','.join(str(i) for j,i in enumerate(BATCH) if k>>j & 1) or '-'
    for k in sorted(hist.keys()|delta.keys()):
        visits.append(dict(mask=k,states=names(k),contexts=common.get(k,0),visits=hist.get(k,0),increment=delta[k]))
        inc[k&511]+=delta[k]
    check(sum(inc.values())==steps[-1]['after'] and sum(inc[k] for k in range(4))==steps[4]['after'],
          'incorrect anchored increments')
    first = one(out/'first.tsv')
    both = steps[1]['after']
    check(first['left']==steps[5]['after'] and first['right']==steps[0]['after']
          and first['both']==both==steps[6]['after'] and first['common']==steps[0]['before']
          and first['combined']==first['left']+first['right']-first['common']
          and first['interaction']==both-first['combined']==delta[3]>0,'wrong first interaction')
    return dict(first=[first],predicted=predicted,visits=visits,
                increments=[dict(states=names(k),changes=k.bit_count(),trees=n) for k,n in sorted(inc.items())]),hist


def optimize(cuts,edges):
    n = len(cuts)
    goal = (1<<n)-1
    suffix = [None]*(goal+1)
    suffix[goal] = 0,0,0,0,1
    for mask in reversed(range(goal)):
        moves = []
        for j in range(n):
            if mask>>j & 1:
                continue
            s,t,w,h,c = suffix[mask | 1<<j]
            v = edges[mask,j]
            moves.append((s+v,max(t,v),w+v,max(h,v),c))
        low,peak = min(r[:2] for r in moves)
        suffix[mask] = (low,peak,max(r[2] for r in moves),min(r[3] for r in moves),sum(r[4] for r in moves))
    low,peak,high,least,count = suffix[0]
    check(count==factorial(n), 'incomplete order search')

    # A large early cost can hide different suffix peaks. Count all
    # minimum-total paths again with the optimal global peak fixed.
    def optimum(worst=False,bound=None):
        ways = Counter({goal:1})
        orders = {goal:()}
        key = 2 if worst else 0
        for mask in reversed(range(goal)):
            candidates = []
            for j in range(n):
                b = mask|1<<j
                if b==mask or not ways[b]:
                    continue
                v = edges[mask,j]
                if (bound is None or v<=bound) and v+suffix[b][key]==suffix[mask][key]:
                    ways[mask] += ways[b]
                    candidates.append((j,)+orders[b])
            if candidates:
                orders[mask] = min(candidates)
        return ways[0],orders[0]

    minimum,_ = optimum()
    tied,best = optimum(bound=peak)
    maximum,worst = optimum(True)
    fixed = tuple(range(n))
    controls = [('minimum',best),('tested',fixed),('reverse',fixed[::-1]),('maximum',worst),
                ('increasing_exterior',tuple(sorted(fixed,key=lambda j:edges[0,j]))),
                ('other_first',(1,0)+fixed[2:]),
                ('anchors_first',fixed[-3:]+fixed[:-3]),
                ('opposite_side_first',fixed[1:-3]+(0,)+fixed[-3:])]
    rows = []
    for name,order in controls:
        mask = 0
        trace = []
        for j in order:
            trace.append(edges[mask,j])
            mask |= 1<<j
        check(mask==goal and len(trace)==n, 'incomplete schedule')
        if name=='tested':
            check(trace==[c['exterior'] for c in cuts], 'wrong physical charge')
        rows.append(dict(order=name,states=','.join(str(cuts[j]['state']) for j in order),
                         costs=','.join(map(str,trace)),total=sum(trace),peak=max(trace),
                         excess=sum(trace)-low))
    check(rows[0]['total']==low and rows[0]['peak']==peak and rows[3]['total']==high
          and 0<tied<=minimum<=count and 0<maximum<=count,'wrong extremal order')
    return dict(order=rows,schedule=[dict(permutations=count,edges=len(edges),min_total=low,
                min_peak=least,peak_at_min=peak,min_total_orders=minimum,tied=tied,max_total=high,max_orders=maximum)])


def orders(out,src,steps,hist):
    result = defaultdict(list)
    for branch,cuts in [('pair',steps[:5]),('batch',steps[5:])]:
        graph = source_graph(src/'batch/21933-all.tsv',cuts)
        donor = imports(src.parent/'enrichment/full/restricted.tsv',cuts)
        n = len(cuts)
        table_path = out/branch/('plan.tsv' if branch=='pair' else 'probes.tsv')
        rows = list(map(numbers,records(table_path)))
        supplied = {(r['set'],r['index']):r for r in rows}
        check(len(rows)==len(supplied),'duplicate charge')
        edge = {}
        for j,c in enumerate(cuts):
            first,seen,old = retired(graph,c['state'])
            source = BATCH.index(c['state'])
            visible=0
            for k,v in enumerate(cuts):
                joint = (1<<source)|(1<<BATCH.index(v['state']))
                if k!=j and any(z&joint==joint for z in hist):
                    visible |= 1<<k
            check(visible==seen and sum(v for m,v in donor.items() if m>>j & 1)==c['donor_rules'],
                  'incorrect conditional owners')
            if branch=='batch':
                check(c['previous']==seen&((1<<j)-1)
                      and sum(v for k,v in donor.items() if k&((1<<(j+1))-1))==c['all_imports']
                      and sum(v for k,v in donor.items() if k&((1<<j)-1))==c['prior_imports'],
                      'different shared imports')
            sampled = 0
            for k in range(1<<n):
                if k>>j & 1:
                    continue
                gone = sum(v for owners,v in old.items() if not owners & ~k)
                fresh = sum(v for owners,v in donor.items() if k & seen & owners)
                edge[k,j] = first-gone+fresh
                if (k,j) in supplied:
                    sampled += 1
                    r = supplied[k,j]
                    check(all(c[h]==r[h] for h in ('state','image','tips','donor_rules'))
                          and r['base']==first-gone and r['donors']==fresh and r['exterior']==edge[k,j],
                          'wrong literal exterior traversal')
            check(sampled>=4 and ((1<<j)-1,j) in supplied,'missing actual landing')
            result['charges'].append(dict(branch=branch,state=c['state'],joint=seen,first=first,
                    retirable=sum(old.values()),sampled=sampled,donor_rules=c['donor_rules'],
                    shared=sum(v for owners,v in donor.items() if owners>>j&1 and owners&((1<<j)-1))))
        check(supplied.keys()<=edge.keys() and len(edge)==n*(1<<(n-1))
              and (branch!='pair' or supplied.keys()==edge.keys()),'incomplete schedule')
        for key,rows in optimize(cuts,edge).items():
            result[key].extend(dict(branch=branch,**v) for v in rows)
    return result


def overlap(out,steps,predicted):
    history=records(out/'history.tsv')
    names='A B H R X W Z P N M D31 D32 D33 pair33 small33 mapped33 V33 K33 pair batch'.split()
    check([r['panel'] for r in history]==names,'missing historical family')
    previous=one(PREV/'d10-distance-union.tsv')
    saved={v['panel']:int(v['trees']) for v in records(PREV/'d10-distance-history.tsv')}
    prior={v['panel']:numbers(v,'panel') for v in records(PREV/'d10-distance-projection.tsv')}
    panels={'pair33':'pair','small33':'small','mapped33':'mapped','V33':'V-optimum','K33':'K-optimum'}
    prior_pairs={frozenset((v['first'],v['second'])):int(v['common'])
                 for v in records(PREV/'d10-distance-comparison.tsv')}
    n={r['panel']:int(r['trees']) for r in history}
    check(all(n[k]==saved[k] for k in names[:11])
          and n['D32']==saved['D'] and n['D33']==previous['final']==saved['G']
          and all(n[k]==prior[q]['trees'] for k,q in panels.items())
          and n['pair']==steps[4]['after'] and n['batch']==steps[-1]['after']
          and previous['score']==629 and not previous['strict_at_radius_three']
          and previous['trees']>n['D33'],'incorrect previous sizes')
    D,E,L,A,G=[n[k] for k in ('D33','pair33','small33','pair','batch')]
    for label,row in zip(names,history,strict=True):
        r=numbers(row,'panel')
        if label in panels:
            name=panels[label]
            def observed(key):
                return n[label] if key==name else prior_pairs[frozenset((key,name))]
            expected=n[label],prior[name]['common_final'],observed('pair'),observed('small')
        elif label in ('pair','batch'):
            expected=(E if label=='pair' else L),D,A,n[label]
        else:
            common=0 if label in ('A','B') else n['R'] if label=='H' else n[label]
            expected=n[label],common,common,common
        check(r['common_B33']==n[label] and
              tuple(r[k] for k in ('common_B32','common_D','common_pair','common_final'))==expected,
              'wrong historical inclusion '+label)

    parents=records(out/'parents.tsv')
    installed=[numbers(v,'relation') for v in parents if v['relation']=='installed']
    other={}
    for v in parents:
        p=numbers(v,'relation')
        j=p['step']
        check(p['tips']==steps[j]['tips'] and p['exteriors']*p['inside']==p['before']
              and p['updated']*p['full']==p['after']
              and p['old_products']>=p['parent_states']>=p['parent_spans']>0
              and p['matched_products']>=p['old_products']
              and (p['mode']!=0 or p['exteriors']==p['updated'])
              and p['exteriors']<=p['updated']
              and (p['inside']==p['full'] if p['mode']==1 else p['inside']<p['full']),
              'wrong active parent partition')
        if v['relation']!='installed':
            k=(j,v['relation'])
            check(k not in other,'duplicate active comparison')
            other[k]=p
    def changed(j,kind,mode,expected,target):
        p=other.pop((j,kind))
        check(p['mode']==mode and p['before']==expected and p['after']==target,'incorrect probe boundary')
    prior_stages={int(v['state']):v for v in records(PREV/'d10-distance-stages.tsv')}
    for j,i in enumerate((1669,8797,31926),2):
        for h,mode in [('old',1),('new',2)]:
            k='active_'+h
            changed(j,'B33_'+h,mode,int(prior_stages[i][k]),steps[j][k])
    probe=next(x for x in records(PREV/'d10-distance-next.tsv') if x['state']=='29645')
    changed(5,'B33_donor',0,int(probe['trees']),steps[5]['active_new'])
    for j,k in ((1,5),(6,0),(14,2),(15,3),(16,4)):
        for h in ('old','new'):
            key='active_'+h
            changed(j,'other_'+h,1,steps[k][key],steps[j][key])
    check(not other,'unknown active probes')

    observed=records(out/'overlap.tsv')
    for j,(s,row,p,q) in enumerate(zip(steps,observed,installed,predicted,strict=True)):
        if j in (0,5):
            seen=known=s['before']
        v=numbers(row,'branch')
        check(j==v['step']==p['step'] and s['branch']==row['branch']
              and all(s[k]==v[k] for k in ('before','active_old','active_new','after','added'))
              and p['before']==s['active_old'] and p['after']==s['active_new']
              and p['matched_products']>=p['new_products']
              and v['common_B32']-seen==v['added_B32']==v['added']-v['added_since_B32']
              and v['common_D']-known==v['added_D']==v['added']-v['added_union']
              and 0<=v['added_D']<=v['added_B32']<=v['added']
              and all(v[k]==value for k,value in q.items()),'incorrect overlap or marked prediction')
        seen,known=v['common_B32'],v['common_D']
    increment=G-D
    fresh=G-L
    total=previous['trees']+increment
    direct,=[numbers(r,'phase') for r in records(PREV/'b33-enrich-result.tsv') if r['phase']=='direct']
    check(known==D and seen==L and D<E<L<G and
          sum(int(v['added_union']) for v in observed[5:])==increment
          and sum(int(v['added_union']) for v in observed[:5])==A-D
          and 0<total-fresh<=direct['common'] and 0<fresh<=direct['new'] and total<direct['total'],
          'incorrect union')
    union=dict(trees=total,previous=previous['trees'],additional=increment,old_replaced=D,final=G,
               common_B32=total-fresh,new_since_B32=fresh,uncertified_at_three=direct['total']-total,
               score=629,strict_at_radius_three=0)
    parts=[('already_priced',D),('pair_B32',E-D),('extra_rights_B32',L-E),('pair_new',A-E),
           ('extra_rights_new',G-L-A+E)]
    check(min(z for _,z in parts)>0 and sum(z for _,z in parts)==G, 'wrong partition')
    partition=[dict(part=k,trees=z,additional=z if j else 0) for j,(k,z) in enumerate(parts)]
    return dict(history=history,parents=parents,overlap=observed,partition=partition,union=[union])


def menus(out,src,steps):
    result=defaultdict(list)
    identities={}
    full=src.parent/'enrichment/full/restricted.tsv'
    for label,path in [('V',src/'batch/21933-all.tsv'),('T',out/'batch/34143-all.tsv')]:
        menu=table(out/f'{label}-candidates.tsv')
        costs=list(map(numbers,records(out/f'{label}-costs.tsv')))
        prices={c['state']:c for c in costs}
        masks=[menu[i]['mask'] for i in ANCHORS[label]]
        check(all(not x&y for x,y in combinations(masks,2)), 'overlapping anchors')
        counts=multiplicity(path)
        check(prices.keys()=={i for i,v in menu.items() if not sum(masks)&v['mask']}
              and len(prices)==len(costs), 'incomplete menu')
        for i,c in prices.items():
            v=menu[i]
            check(c['image']==v['image'] and c['tips']==v['tips'] and c['multiplicity']==counts[v['mask']]
                  and 0<c['first']<=c['last'] and c['after']>=c['before']==v['exterior']
                  and c['added_last']==(v['full']-v['inside'])*c['after'] and c['added_first']==v['gain'],
                  'incorrect conditional charge')
        current=prepare(out,src,label,True)
        for k,r in current.items():
            result[k].extend(r)
        selection=records(out/f'{label}-selected.tsv')
        result['selected'].extend(dict(source=label,**row) for row in selection)
        if label=='T':
            for row in selection:
                if row['panel']!='T-small' or row['part']=='anchor':
                    continue
                i=int(row['state'])
                c=menu[i]
                span=c['mask']
                groups=defaultdict(list)
                for v in steps[5:14]:
                    mask=v['mask']
                    check(mask!=span,'expected a reopened span')
                    common=mask&span
                    relation=('outside' if not common else 'inside' if common==span
                              else 'contains' if common==mask else 'crosses')
                    groups[relation].append(str(v['state']))
                check(groups['inside'] or groups['contains'],'missing nesting')
                result['nested'].append(dict(state=i,image=c['image'],tips=c['tips'],mask=f'{span:x}',
                    **{tag:','.join(groups[tag]) or '-' for tag in ('inside','contains','crosses','outside')}))
        winner,=current['optimization']
        key=(winner['pair_left'],winner['pair_right'])
        if label=='T':
            cuts=[menu[i] for i in (*key,*ANCHORS[label])]
        top=sorted(prices,key=lambda i:(-prices[i]['added_last'],i))
        actual=BATCH[:9] if label=='V' else key
        for j,i in enumerate(top):
            if j<10 or i in actual or i in key:
                result['costs'].append(dict(source=label,rank=j+1,**prices[i]))
        result['screen'].append(dict(source=label,positive=len(menu),disjoint=len(prices),
            spans=len({menu[i]['mask'] for i in prices}),images=len({r['image'] for r in costs}),
            anchor_total=costs[0]['anchor_total']))
        identities[label]=[(menu[i]['image'],menu[i]['mask'],menu[i]['inside'],menu[i]['full']) for i in ANCHORS[label]]
    check(identities['V']==identities['T'],'anchor identities changed')
    expected={v['panel']:v for v in result['crossing']}
    actual=records(out/'projection.tsv')
    names=[v['panel'] for v in actual]
    check(set(names)==expected.keys() and len(names)==len(expected),'missing joint projection')
    previous=one(PREV/'d10-distance-union.tsv')
    D,A,G=previous['final'],steps[4]['after'],steps[-1]['after']
    historic={v['panel']:numbers(v,'panel') for v in records(out/'history.tsv')}
    check(expected['pair']['trees']==A and expected['batch']['trees']==G
          and expected['T-pair']['anchors']==G,'changed anchored objective')
    for row in actual:
        name=row['panel']
        r=numbers(row,'panel')
        p=expected[name]
        check(r['trees']==p['trees'] and r['states']==3+p['left_states']+p['right_states']
              and r['states']>=r['images']>=3 and r['common_D']==D
              and D<=r['common_E']<=r['common_L']<=r['common_B32']<=r['trees']
              and r['common_E']<=r['common_pair']<=r['common_final']<=min(G,r['trees'])
              and (not p['priced'] or r['common_final']==r['trees'])
              and (p['source']!='T' or r['common_final']==G), 'wrong named projection')
        for field,label in (('common_mapped','mapped33'),('common_optimum','V33')):
            v=historic[label]
            check(v['common_D']==D and D<=r[field]<=min(r['common_B32'],v['trees'])
                  and r[field]>=r['common_final']+v['common_final']-G
                  and (name not in ('pair','V-pair') or r[field]==v['common_pair'])
                  and (name not in ('batch','V-small') or r[field]==v['common_final']),
                  'wrong historical projection')
        result['projection'].append(dict(panel=name,**r,
                additional=r['trees']-r['common_final'],lost=G-r['common_final']))
    allplans={v['panel']:v for v in result['projection']}
    for marked,chosen in [('pair','V-pair'),('batch','V-small')]:
        check(all(value==allplans[chosen][key] for key,value in allplans[marked].items() if key!='panel'),
              'wrong one-left optimum')
    tags=sorted(t for t in names if '-' in t)
    for (a,b),v in zip(combinations(tags,2),records(out/'comparison.tsv'),strict=True):
        x,y=allplans[a],allplans[b]
        r=numbers(v,'first','second')
        check((v['first'],v['second'])==(a,b) and D<=r['common']<=min(x['trees'],y['trees'])
              and r['common']>=x['common_final']+y['common_final']-G
              and x['trees']-r['common']==r['first_only'] and y['trees']-r['common']==r['second_only']
              and r['combined']==x['trees']+r['second_only'],'wrong projected comparison')
        result['comparison'].append(v)
    directory=out/'next'
    for c,r in zip(cuts[:2],active(directory),strict=True):
        i=r['state']
        gate=one(directory/f'{i}-gate.tsv')
        check(all(c[k]==r[k] for k in ('state','image','tips','mask')) and i==gate['state']
              and r['before']==steps[13]['after'] and r['active_new']==gate['trees']
              and r['active_new']-r['active_old']==gate['added']==r['added']==prices[i]['added_first']
              and r['exterior']==prices[i]['first'] and 0<=gate['miss']<=gate['original_exposed'],
              'incorrect next gate')
        result['next'].append(dict(image=c['image'],exterior=r['exterior'],gain=prices[i]['added_last'],**gate))
    pair=expected['T-pair']
    check(sum(v['gain'] for v in result['next'])+G+pair['interaction']==pair['trees'],
          'incorrect prospective interaction')
    graph=source_graph(out/'batch/34143-all.tsv',cuts)
    donor=imports(full,cuts)
    totals=[retired(graph,i['state']) for i in cuts]
    graph_edges={}
    for row in records(directory/'plan.tsv'):
        r=numbers(row)
        k,j=r['set'],r['index']
        first,seen,old=totals[j]
        base=first-sum(v for owners,v in old.items() if not owners & ~k)
        fresh=sum(v for owners,v in donor.items() if k & seen & owners)
        check((k,j) not in graph_edges and 0<=k<32 and 0<=j<5 and not k>>j & 1
              and all(cuts[j][h]==r[h] for h in ('state','image','tips'))
              and r['base']==base and r['donors']==fresh and r['exterior']==base+fresh
              and r['donor_rules']==sum(v for owners,v in donor.items() if owners>>j & 1),'bad projected charge')
        graph_edges[k,j]=r['exterior']
    check(len(graph_edges)==80,'missing proposed schedule')
    from itertools import permutations
    for order in permutations(range(5)):
        mask,trace=0,[]
        for j in order:
            trace.append(graph_edges[mask,j])
            mask|=1<<j
        result['next-order'].append(dict(states=','.join(str(cuts[j]['state']) for j in order),
                         costs=','.join(map(str,trace)),total=sum(trace),peak=max(trace)))
    result['next-order'].sort(key=lambda q:(q['total'],q['peak'],q['states']))
    return result
