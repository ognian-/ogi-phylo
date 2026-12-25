"""Independent marked intersections, historical restrictions and costs."""
from collections import Counter,defaultdict
from itertools import combinations
from pathlib import Path

from b20_distance_report import check, records, one
from b24_distance_report import digest
from b28_distance_report import numbers
from b29_distance_report import table, multiplicity
from b30_distance_volume import contexts, split
from b31_distance_report import active
from b32_distance_growth import size
from b33_distance_order import imports, source_graph, retired
from b34_distance_growth import optimize
from b35_distance_screen import RIGHT, ANCHORS, prepare, anchors

PREV=Path(__file__).resolve().parents[2]/'publication/A34-B34'
PAIR=(32415,37765)+ANCHORS
BATCH=(32415,)+RIGHT+ANCHORS


def stages(out,src):
    previous=table(src/'T-candidates.tsv')
    current=table(out/'T-candidates.tsv')
    steps=[]
    def equal(a,b):
        check(digest(a)==digest(b),'changed common intervention')
    for label,order in [('duo',PAIR),('batch',BATCH)]:
        entry=None
        for j,(i,r) in enumerate(zip(order,active(out/label),strict=True)):
            c,d=current[i],previous[i]
            check(r['state']==i and all(r[k]==c[k] for k in ('tips','image','mask'))
                  and all(c[k]==d[k] for k in ('mask','inside','exterior'))
                  and (c['full']==d['full'] if i in RIGHT else c['full']>d['full'])
                  and (entry is None or entry==r['before'])
                  and r['active_new']-r['active_old']==r['added']==r['after']-r['before']>0
                  and r['active_new']*c['inside']==r['active_old']*c['full'], 'invalid stage or donor')
            entry=r['after']
            if label=='batch' and j<2:
                check(all(v==r[k] for k,v in steps[j].items() if k!='branch'),'different prefix')
                for tag in ('old','new','all'):
                    equal(out/f'duo/{i}-{tag}.tsv',out/f'batch/{i}-{tag}.tsv')
            else:
                steps.append(dict(branch=label,**r))
    equal(src/'next/32415-old.tsv',out/'duo/32415-old.tsv')
    return steps


def marked(out,src,steps):
    current = table(out/'T-candidates.tsv')
    previous = table(src/'T-candidates.tsv')
    cuts = [current[i] for i in BATCH]
    path = src/'batch/34143-all.tsv'
    common,hist = contexts(path,cuts)
    check(all((k&14).bit_count()<=1 for k in hist), 'two right states on one tree')
    delta = split(common,cuts)
    original = [c['inside'] for c in cuts]
    prior = [previous[i]['full'] for i in BATCH]
    full = [current[i]['full'] for i in BATCH]
    panels = dict(D=[prior[j] if i in ANCHORS else original[j] for j,i in enumerate(BATCH)],
                  E=[prior[j] if i in PAIR else original[j] for j,i in enumerate(BATCH)],
                  L=prior, B33=prior,
                  duo=[full[j] if i in PAIR else original[j] for j,i in enumerate(BATCH)])
    predicted = []
    for j,s in enumerate(steps):
        if j==0:
            live=original.copy()
        if j==5:
            live=full[:2]+original[2:]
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
        inc[k&15]+=delta[k]
    check(sum(inc.values())==steps[-1]['after'] and sum(inc[k] for k in range(4))==steps[4]['after'],
          'incorrect anchored increments')
    first = one(out/'first.tsv')
    both = steps[1]['after']
    check(first['left']==steps[0]['after'] and first['right']==steps[0]['before']+current[37765]['gain']
          and first['both']==both and first['common']==steps[0]['before']
          and first['combined']==first['left']+first['right']-first['common']
          and first['interaction']==both-first['combined']==delta[3]>0,'wrong first interaction')
    return dict(first=[first],predicted=predicted,visits=visits,
                increments=[dict(states=names(k),changes=k.bit_count(),trees=n) for k,n in sorted(inc.items())]),hist


def orders(out,src,steps,hist):
    result = defaultdict(list)
    for branch,cuts in [('duo',steps[:5]),('batch',active(out/'batch'))]:
        graph = source_graph(src/'batch/34143-all.tsv',cuts)
        donor = imports(src.parent/'enrichment/full/restricted.tsv',cuts)
        n = len(cuts)
        table_path = out/branch/'plan.tsv'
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
        check(len(edge)==n*(1<<(n-1)) and supplied.keys()==edge.keys(),'incomplete schedule')
        for key,rows in optimize(cuts,edge).items():
            result[key].extend(dict(branch=branch,**v) for v in rows)
    return result


def overlap(out,steps,predicted):
    history=records(out/'history.tsv')
    names='A B H R X W Z P N M D31 D32 D33 D34 PA34 pair34 small34 opt34 V34 duo batch'.split()
    check([r['panel'] for r in history]==names,'missing historical family')
    previous=one(PREV/'d10-distance-union.tsv')
    saved={v['panel']:numbers(v,'panel') for v in records(PREV/'d10-distance-history.tsv')}
    saved.update(D34=saved['batch'],PA34=saved['pair'])
    prior={v['panel']:numbers(v,'panel') for v in records(PREV/'d10-distance-projection.tsv')}
    panels={'pair34':'T-pair','small34':'T-small','opt34':'T-optimum','V34':'V-optimum'}
    rebuilt=records(out/'prior.tsv')
    check(sorted(v['panel'] for v in rebuilt)==sorted(panels.values()) and all(
          all(prior[v['panel']][k]==w for k,w in numbers(v,'panel').items()) for v in rebuilt),
          'incorrect previous proposals')
    prior_pairs={frozenset((v['first'],v['second'])):int(v['common'])
                 for v in records(PREV/'d10-distance-comparison.tsv')}
    n={r['panel']:int(r['trees']) for r in history}
    check(all(n[k]==saved[k]['trees'] for k in names[:15]) and n['D34']==previous['final']
          and all(n[k]==prior[q]['trees'] for k,q in panels.items())
          and n['duo']==steps[4]['after'] and n['batch']==steps[-1]['after']
          and previous['score']==629 and not previous['strict_at_radius_three']
          and previous['trees']>n['D34'],'incorrect previous sizes')
    D,E,L,A,G=[n[k] for k in ('D34','pair34','small34','duo','batch')]
    for label,row in zip(names,history,strict=True):
        r=numbers(row,'panel')
        if label in panels:
            name=panels[label]
            def observed(key):
                return n[label] if key==name else prior_pairs[frozenset((key,name))]
            expected=n[label],prior[name]['common_final'],observed('T-pair'),observed('T-small')
        elif label in ('duo','batch'):
            expected=(E if label=='duo' else L),D,A,n[label]
        else:
            common=saved[label]['common_final']
            expected=n[label],common,common,common
        check(r['common_B34']==n[label] and
              tuple(r[k] for k in ('common_B33','common_D','common_duo','common_final'))==expected,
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
    prior_stages={int(v['state']):v for v in records(PREV/'d10-distance-stages.tsv') if v['branch']=='batch'}
    for j,i in enumerate((1739,9469,34608),2):
        for h,mode in [('old',1),('new',2)]:
            k='active_'+h
            changed(j,'B34_'+h,mode,int(prior_stages[i][k]),steps[j][k])
            changed(j+5,'duo_'+h,1,steps[j][k],steps[j+5][k])
    probe,right = map(numbers,records(PREV/'d10-distance-next.tsv'))
    check(probe['state']==32415 and right['state']==37765,'unexpected T probes')
    changed(0,'B34_donor',0,probe['trees'],steps[0]['active_new'])
    for j in (1,5,6):
        i=steps[j]['state']
        if j==1:
            v=dict(active_old=right['trees']-right['added'],active_new=right['trees'])
        else:
            row,=records(out/f'probe/{i}.tsv')
            v=numbers(row,'mask')
            check(v['state']==i and v['before']==steps[0]['before'] and v['image']==steps[j]['image']
                  and int(row['mask'],16)==steps[j]['mask'],'wrong single probe')
        for side in ('old','new'):
            key='active_'+side
            changed(j,'alone_'+side,1,v[key],steps[j][key])
    check(not other,'unknown active probes')

    observed=records(out/'overlap.tsv')
    for j,(s,row,p,q) in enumerate(zip(steps,observed,installed,predicted,strict=True)):
        if j in (0,5):
            prior_step=predicted[1]
            seen=prior_step['common_B33'] if j==5 else s['before']
            known=prior_step['common_D'] if j==5 else s['before']
        v=numbers(row,'branch')
        check(j==v['step']==p['step'] and s['branch']==row['branch']
              and all(s[k]==v[k] for k in ('before','active_old','active_new','after','added'))
              and p['before']==s['active_old'] and p['after']==s['active_new']
              and p['matched_products']>=p['new_products']
              and v['common_B33']-seen==v['added_B33']==v['added']-v['added_since_B33']
              and v['common_D']-known==v['added_D']==v['added']-v['added_union']
              and 0<=v['added_D']<=v['added_B33']<=v['added']
              and all(v[k]==value for k,value in q.items()),'incorrect overlap or marked prediction')
        seen,known=v['common_B33'],v['common_D']
    increment=G-D
    fresh=G-L
    total=previous['trees']+increment
    direct,=[numbers(r,'phase') for r in records(PREV/'b34-enrich-result.tsv') if r['phase']=='direct']
    check(known==D and seen==L and D<E<L<G and
          sum(int(v['added_union']) for v in observed[:2]+observed[5:])==increment
          and sum(int(v['added_union']) for v in observed[:5])==A-D
          and 0<total-fresh<=direct['common'] and 0<fresh<=direct['new'] and total<direct['total'],
          'incorrect union')
    union=dict(trees=total,previous=previous['trees'],additional=increment,old_replaced=D,final=G,
               common_B33=total-fresh,new_since_B33=fresh,uncertified_at_three=direct['total']-total,
               score=629,strict_at_radius_three=0)
    parts=[('already_priced',D),('pair_B33',E-D),('extra_rights_B33',L-E),('pair_new',A-E),
           ('extra_rights_new',G-L-A+E)]
    check(min(z for _,z in parts)>0 and sum(z for _,z in parts)==G, 'wrong partition')
    partition=[dict(part=k,trees=z,additional=z if j else 0) for j,(k,z) in enumerate(parts)]
    return dict(history=history,parents=parents,overlap=observed,partition=partition,union=[union])


def menus(out,src,steps):
    result=defaultdict(list)
    identities={}
    from io import StringIO
    from contextlib import redirect_stdout
    from b35_distance_screen import commands
    text=StringIO()
    with redirect_stdout(text):
        commands(out)
    check(text.getvalue()==(out/'anchors.txt').read_text(),'wrong source anchors')
    full=src.parent/'enrichment/full/restricted.tsv'
    for label,path in [('T',src/'batch/34143-all.tsv'),('U',out/'batch/37653-all.tsv')]:
        menu=table(out/f'{label}-candidates.tsv')
        costs=list(map(numbers,records(out/f'{label}-costs.tsv')))
        prices={c['state']:c for c in costs}
        masks=[menu[i]['mask'] for i in anchors(out,label)]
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
        if label=='U':
            for row in selection:
                if row['panel']!='U-small' or row['part']=='anchor':
                    continue
                i=int(row['state'])
                c=menu[i]
                span=c['mask']
                groups=defaultdict(list)
                for v in steps[:2]+steps[5:7]:
                    mask=v['mask']
                    common=mask&span
                    relation=('equal' if common==mask==span else 'outside' if not common else 'inside' if common==span
                              else 'contains' if common==mask else 'crosses')
                    groups[relation].append(str(v['state']))
                result['nested'].append(dict(state=i,image=c['image'],tips=c['tips'],mask=f'{span:x}',
                    **{tag:','.join(groups[tag]) or '-' for tag in ('equal','inside','contains','crosses','outside')}))
        winner,=current['optimization']
        key=(winner['pair_left'],winner['pair_right'])
        # Include every right offer against the leading left, even those
        # on disjoint spans which never occur together in the grammar.
        chosen={int(v['state']) for v in selection
                if v['panel']==label+'-small' and v['part']=='right'}
        panels={r['panel']:r for r in current['crossing']}
        support=[]
        for row in records(out/f'{label}-interactions.tsv'):
            v=numbers(row)
            i,j=v['left'],v['right']
            if i!=key[0]:
                continue
            left,right=menu[i],menu[j]
            check(not left['mask']&right['mask'],'joint support on overlapping spans')
            support.append(dict(source=label,**v,left_tips=left['tips'],right_tips=right['tips'],
                           right_gain=prices[j]['added_last'],pair=int(j==key[1]),small=int(j in chosen)))
        check(len(support)==winner['right'] and winner['small_left']==key[0]
              and sum(v['interaction'] for v in support if v['pair'])==panels[label+'-pair']['interaction']
              and sum(v['interaction'] for v in support if v['small'])==panels[label+'-small']['interaction'],
              'wrong selected support')
        result['joint'].extend(support)
        if label=='T':
            check(key==(32415,37765) and winner['small_left']==32415 and winner['small_right']==3,
                  'changed T pair or one-left optimum')
        if label=='U':
            cuts=[menu[i] for i in (*key,*anchors(out,label))]
        top=sorted(prices,key=lambda i:(-prices[i]['added_last'],i))
        actual=BATCH[:4] if label=='T' else key
        for j,i in enumerate(top):
            if j<10 or i in actual or i in key:
                result['costs'].append(dict(source=label,rank=j+1,**prices[i]))
        result['screen'].append(dict(source=label,positive=len(menu),disjoint=len(prices),
            spans=len({menu[i]['mask'] for i in prices}),images=len({r['image'] for r in costs}),
            anchor_total=costs[0]['anchor_total']))
        identities[label]=[(menu[i]['image'],menu[i]['mask'],menu[i]['inside'],menu[i]['full']) for i in anchors(out,label)]
    check(identities['T']==identities['U'],'anchor identities changed')
    expected={v['panel']:v for v in result['crossing']}
    actual=records(out/'projection.tsv')
    names=[v['panel'] for v in actual]
    check(set(names)==expected.keys() and len(names)==len(expected),'missing joint projection')
    previous=one(PREV/'d10-distance-union.tsv')
    D,A,G=previous['final'],steps[4]['after'],steps[-1]['after']
    historic={v['panel']:numbers(v,'panel') for v in records(out/'history.tsv')}
    check(expected['duo']['trees']==A and expected['batch']['trees']==G
          and expected['U-pair']['anchors']==G,'changed anchored objective')
    for row in actual:
        name=row['panel']
        r=numbers(row,'panel')
        p=expected[name]
        check(r['trees']==p['trees'] and r['states']==3+p['left_states']+p['right_states']
              and r['states']>=r['images']>=3 and r['common_D']==D
              and D<=r['common_E']<=r['common_L']<=r['common_B33']<=r['trees']
              and r['common_E']<=r['common_duo']<=r['common_final']<=min(G,r['trees'])
              and (not p['priced'] or r['common_final']==r['trees'])
              and (p['source']!='U' or r['common_final']==G), 'wrong named projection')
        for field,label in (('common_T34','opt34'),('common_V34','V34')):
            v=historic[label]
            check(v['common_D']<=r[field]<=min(r['common_B33'],v['trees'])
                  and r[field]>=r['common_final']+v['common_final']-G
                  and (name!='duo' or r[field]==v['common_duo'])
                  and (name!='batch' or r[field]==v['common_final']),
                  'wrong historical projection')
        result['projection'].append(dict(panel=name,**r,
                additional=r['trees']-r['common_final'],lost=G-r['common_final']))
    allplans={v['panel']:v for v in result['projection']}
    for marked,chosen in [('duo','T-pair'),('batch','T-small')]:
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
    pair,small,maximum=(allplans[k]['trees'] for k in ('U-pair','U-small','U-optimum'))
    overlap={frozenset((r['first'],r['second'])):int(r['common']) for r in result['comparison']}
    def shared(a,b):
        return overlap[frozenset(('U-'+a,'U-'+b))]
    remaining=pair-shared('pair','optimum')
    check(shared('pair','small')==pair<small<maximum and
          0<remaining==small-shared('small','optimum'),'wrong marginal beyond U optimum')
    for r in result['joint']:
        check(bool(r['contexts'])==(r['source']=='T' or bool(r['pair'])),'unexpected left-right support')
    directory=out/'next'
    for c,r in zip(cuts[:2],active(directory),strict=True):
        i=r['state']
        gate=one(directory/f'{i}-gate.tsv')
        check(all(c[k]==r[k] for k in ('state','image','tips','mask')) and i==gate['state']
              and r['before']==steps[6]['after'] and r['active_new']==gate['trees']
              and r['active_new']-r['active_old']==gate['added']==r['added']==prices[i]['added_first']
              and r['exterior']==prices[i]['first'] and 0<=gate['miss']<=gate['original_exposed'],
              'incorrect next gate')
        result['next'].append(dict(image=c['image'],exterior=r['exterior'],gain=prices[i]['added_last'],**gate))
    pair=expected['U-pair']
    check(sum(v['gain'] for v in result['next'])+G+pair['interaction']==pair['trees'],
          'incorrect prospective interaction')
    graph=source_graph(out/'batch/37653-all.tsv',cuts)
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
