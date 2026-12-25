"""Certify crossing proposals on the two B35 menus by weighted antichains."""
from collections import defaultdict
from itertools import combinations
from pathlib import Path
from sys import argv

from b20_distance_report import check, emit, records
from b28_distance_report import numbers
from b29_distance_report import table
from b32_distance_cross import flow, choices, crosses
from b33_distance_cross import replay

RIGHT=(37765,16454,37653)
ANCHORS=(1810,10142,38233)


def anchors(out,label):
    m=table(out/'T-candidates.tsv')
    if label=='T':
        return ANCHORS
    menu=table(out/'U-candidates.tsv')
    result=[]
    for i in ANCHORS:
        a=m[i]
        j,=[k for k,c in menu.items() if all(c[z]==a[z] for z in ('mask','image','inside','full'))]
        result.append(j)
    return tuple(result)


def seeds(out,label):
    original=table(out/'T-candidates.tsv')
    menu=table(out/f'{label}-candidates.tsv')
    inactive=sum(menu[i]['mask'] for i in anchors(out,label))
    candidates={i:c['mask'] for i,c in menu.items() if not inactive&c['mask']}
    groups=[]
    for i in (32415,37765):
        ids=[j for j,x in candidates.items() if original[i]['mask']&x]
        check(ids,'no candidates')
        universal=next((k for k in ids if all(candidates[k]&candidates[j] for j in ids)),None)
        check(universal is not None,'no joint seed')
        groups.append(universal)
    return tuple(groups)


def commands(out):
    for label in ('T','U'):
        menu=table(out/f'{label}-candidates.tsv')
        for i in anchors(out,label):
            print(label,i,menu[i]['image'])
        print(label+'-seeds',*seeds(out,label))

def data(out,label):
    a,b = seeds(out,label)
    menu = table(out/f'{label}-candidates.tsv')
    costs = {v['state']:v for v in map(numbers,records(out/f'{label}-costs.tsv'))}
    masks = {i:menu[i]['mask'] for i in costs}
    left = sorted(i for i,x in masks.items() if x & masks[a])
    right = sorted(i for i,x in masks.items() if x & masks[b])
    check(len(right)==len({masks[i] for i in right})
          and set(left+right)==costs.keys()
          and all(not masks[i] & masks[j] for i in left for j in right), 'wrong two-sided menu')
    rows = records(out/f'{label}-interactions.tsv')
    interaction = {}
    seen = 0
    for v in rows:
        i,j = int(v['left']),int(v['right'])
        n,h = int(v['contexts']),int(v['interaction'])
        a,b = menu[i],menu[j]
        check(n>=0 and n*a['inside'] <= costs[j]['after'] and n*b['inside'] <= costs[i]['after']
              and h == n*(a['full']-a['inside'])*(b['full']-b['inside']), 'wrong joint derivative')
        interaction[i,j] = h
        seen += int(n>0)
    check(len(rows) == len(interaction) == len(left)*len(right)
          and all((i,j) in interaction for i in left for j in right), 'missing pair counts')
    return menu,costs,masks,left,right,interaction,seen


def prepare(out,src,label,verify=False):
    active = anchors(out,label)
    menu,costs,masks,left,right,h,seen = data(out,label)
    path = src/'batch/34143-all.tsv' if label=='T' else out/'batch/37653-all.tsv'
    replay(path,menu,costs,left,right,h,active)
    groups = defaultdict(list)
    for i in left:
        groups[masks[i]].append(i)
    spans = sorted(groups)
    links = [(i,j) for i,a in enumerate(spans) for j in range(i+1,len(spans)) if a&spans[j] == a]
    gain = {i:c['added_last'] for i,c in costs.items()}
    sets = choices(right,masks)
    check(len(sets)>1 and (label!='T' or len(sets)==66),'missing right-hand alternative')

    # A flow is only a way to find the witness. The checker uses its
    # nonnegative edge amounts and the antichain directly, with no search.
    witnesses,primal = defaultdict(list),defaultdict(list)
    if verify:
        for v in records(out/f'{label}-flow.tsv'):
            witnesses[v['purpose']].append(tuple(int(v[k]) for k in ('lower','upper','amount')))
        for v in records(out/f'{label}-cuts.tsv'):
            primal[v['purpose']].append(int(v['group']))
    certificates = []
    ordered = []
    def optimum(purpose,w):
        weights = [sum(w[i] for i in groups[m]) for m in spans]
        if not verify:
            primal[purpose],witnesses[purpose] = flow(weights,links)
        S,arcs = primal[purpose],witnesses[purpose]
        incoming,outgoing = [0]*len(spans),[0]*len(spans)
        for i,j,v in arcs:
            check(0<=i<j<len(spans) and spans[i]&spans[j] == spans[i] and v>0,
                  'not a proper inclusion arc')
            outgoing[i] += v
            incoming[j] += v
        upper = sum(weights)-sum(outgoing)
        check(all(max(incoming[i],outgoing[i]) <= v for i,v in enumerate(weights))
              and all(0<=i<len(spans) for i in S)
              and all(spans[i]&spans[j] not in (spans[i],spans[j]) for i,j in combinations(S,2))
              and sum(weights[i] for i in S) == upper, 'invalid weighted antichain certificate')
        ordered.append(purpose)
        certificates.append(dict(purpose=purpose,spans=len(spans),inclusions=len(links),selected=len(S),
                                 total=sum(weights),positive_arcs=len(arcs),flow=sum(outgoing),upper=upper))
        return upper,tuple(sorted(i for j in S for i in groups[spans[j]]))

    base,A = optimum('marginal',gain)
    check(all(crosses(masks[i],masks[j]) or masks[i]==masks[j] for i,j in combinations(A,2)),
          'disjoint offers in left witness')
    extra = {}
    for j in right:
        extra[j],_ = optimum(str(j),{i:h[i,j] for i in left})

    def add(Y,terms):
        return sum(gain[j]+terms[j] for j in Y)

    actual = {j:sum(h[i,j] for i in A) for j in right}
    best,B = max((add(Y,actual),Y) for Y in sets)
    # Discard only the right selections whose independent interaction
    # maxima cannot catch the incumbent. Certify the rest explicitly.
    possible=[Y for Y in sets if add(Y,extra)>=best]
    optima = []
    for k,Y in enumerate(possible):
        weights = {i:gain[i]+sum(h[i,j] for j in Y) for i in left}
        val,X = optimum('conditional-'+str(k),weights)
        check(all(masks[i]==masks[j] or crosses(masks[i],masks[j]) for i,j in combinations(X,2)),
              'noncrossing conditional optimum')
        optima.append((val+sum(gain[j] for j in Y),X,Y))
    optimum_total,A,B = max(optima)
    check(optimum_total>=base+best,'lost incumbent')
    rival = max((add(Y,extra) for Y in sets if add(Y,extra)<best),default=0)
    if verify:
        check(set(witnesses)==set(primal)==set(ordered),'stray flow or antichain')
    else:
        emit(out/f'{label}-flow.tsv',[dict(purpose=tag,lower=i,upper=j,amount=c) for tag in ordered
                             for i,j,c in witnesses[tag]])
        emit(out/f'{label}-cuts.tsv',[dict(purpose=tag,group=i) for tag in ordered for i in primal[tag]])

    price, = {v['anchor_total'] for v in costs.values()}
    panel,selected = [],[]
    def build(name,X,Y):
        check(all(masks[i]==masks[j] or crosses(masks[i],masks[j]) for i,j in combinations(X,2))
              and tuple(sorted(Y)) in sets, 'illegal projection')
        f,g,k = sum(gain[i] for i in X),sum(gain[j] for j in Y),sum(h[i,j] for i in X for j in Y)
        panel.append(dict(panel=name,source=label,left_states=len(X),left_spans=len({masks[i] for i in X}),
                          right_states=len(Y),anchors=price,left=f,right=g,interaction=k,
                          trees=price+f+g+k,priced=int(label=='T' and set(X)<={32415} and set(Y)<=set(RIGHT))))
        for part,ids in (('left',X),('right',Y),('anchor',active)):
            for i in ids:
                selected.append(dict(panel=name,part=part,state=i,image=menu[i]['image']))
    # Given the best single left marginal, admit every rival that
    # can catch it even with all of its interaction columns granted.
    first=max(gain[i] for i in left)
    survivors = [i for i in left if gain[i]+sum(h[i,j] for j in right)>=first]
    pair = max((gain[i]+gain[j]+h[i,j],i,j) for i in survivors for j in right)
    small = max((gain[i]+sum(gain[j]+h[i,j] for j in Y),i,Y) for i in survivors for Y in sets)
    if label=='T':
        build('anchors',(),())
        build('left',(32415,),())
        build('right',(),(37765,))
        build('duo',(32415,),(37765,))
        build('rights',(),RIGHT)
        build('batch',(32415,),RIGHT)
    else:
        build('U-left',(pair[1],),())
        build('U-right',(),(pair[2],))
    build(label+'-pair',(pair[1],),(pair[2],))
    build(label+'-small',(small[1],),small[2])
    build(label+'-optimum',A,B)
    path = out/f'{label}-selected.tsv'
    if verify:
        check(records(path)==[{k:str(v) for k,v in x.items()} for x in selected], 'wrong projected selection')
    else:
        emit(path,selected)
    bounds = [dict(source=label,left=len(left),right=len(right),pairs=len(h),visited=seen,choices=len(sets),
                   base=base,winning_increment=optimum_total-base,rival_bound=rival,
                   conditional=len(possible),left_survivors=len(survivors),pair_left=pair[1],
                   pair_right=pair[2],pair_gain=pair[0],small_left=small[1],small_right=len(small[2]),small_gain=small[0])]
    return dict(crossing=panel,duals=[dict(source=label,**c) for c in certificates],optimization=bounds)


if __name__ == '__main__':
    out,src = map(Path,argv[1:])
    if argv[2]=='setup':
        commands(out)
        raise SystemExit(0)
    for label in ('T','U'):
        results = prepare(out,src,label)
        for t in results['crossing']+results['optimization']:
            print(' '.join(k+'='+('%.12g'%v if isinstance(v,int) else v) for k,v in t.items()))
