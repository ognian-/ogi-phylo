"""Check the B32 two-sided relaxation before and after the ten changes."""
from collections import defaultdict
from itertools import combinations
from pathlib import Path
from sys import argv

from b20_distance_report import check, emit, records
from b28_distance_report import numbers
from b29_distance_report import table
from b32_distance_cross import flow, choices, crosses, NINE

RIGHT = (14469,31397,31503,31518,31522,31491)
ALIASES = (21930,21931,21932,21933)
ANCHORS = (1669,8797,31926)
LATER = (1739,9469,34608)


def replay(path,menu,costs,left,right,interaction,anchors):
    """Rebuild the joint contexts by marking occurrences of right states.

    Unlike the conditional C++ evaluations this uses no expanded right
    donor. Each context counts all choices with the marked hole left out.
    """
    inside,marked,products,active = [],[],[],[]
    rights,states = set(right),set(left)
    with path.open() as stream:
        next(stream)
        for line in stream:
            i,span,n,pairs = line.split()
            i,n = int(i),int(n)
            check(i==len(inside), 'wrong source state order')
            arcs = [] if pairs=='-' else [tuple(map(int,p.split('/'))) for p in pairs.split(',')]
            if i in costs or i in anchors:
                check(menu[i]['mask']==int(span,16) and menu[i]['inside']==n, 'wrong menu identity')
            if i in anchors:
                arcs = []
                volume = menu[i]['full']
            else:
                volume = sum(inside[x]*inside[y] for x,y in arcs) if arcs else 1
            row = defaultdict(int)
            if i in rights:
                row[i] = 1
            for x,y in arcs:
                for j,v in marked[x].items():
                    row[j] += v*inside[y]
                for j,v in marked[y].items():
                    row[j] += v*inside[x]
            inside.append(volume)
            marked.append(row)
            products.append(arcs)
            active.append(i in states or any(active[x] or active[y] for x,y in arcs))
    check(all(inside[-1]==c['anchor_total'] for c in costs.values())
          and marked[-1]=={j:costs[j]['after'] for j in right}, 'incorrect anchored right counts')
    outer = [0]*len(inside)
    outer[-1] = 1
    contexts = [defaultdict(int) for _ in inside]
    for i in reversed(range(len(inside))):
        if not active[i] or not outer[i]:
            continue
        for a,b in products[i]:
            for x,y in ((a,b),(b,a)):
                if not active[x]:
                    continue
                outer[x] += outer[i]*inside[y]
                for j,v in marked[y].items():
                    contexts[x][j] += outer[i]*v
                for j,v in contexts[i].items():
                    contexts[x][j] += v*inside[y]
    change = {i:menu[i]['full']-menu[i]['inside'] for i in costs}
    for i in left:
        check(outer[i]==costs[i]['after'] and all(
            interaction[i,j]==contexts[i].get(j,0)*change[i]*change[j] for j in right),
            'incorrect marked pair count')


def data(out,label):
    a,b = (21930,31491) if label=='K' else (29645,33903)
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
    anchors = ANCHORS if label=='K' else LATER
    menu,costs,masks,left,right,h,seen = data(out,label)
    path = src/'batch/28502-all.tsv' if label=='K' else out/'batch/21933-all.tsv'
    replay(path,menu,costs,left,right,h,anchors)
    groups = defaultdict(list)
    for i in left:
        groups[masks[i]].append(i)
    spans = sorted(groups)
    links = [(i,j) for i,a in enumerate(spans) for j in range(i+1,len(spans)) if a&spans[j] == a]
    gain = {i:c['added_last'] for i,c in costs.items()}
    sets = choices(right,masks)
    check(len(sets)==(8110 if label=='K' else 2102),'missing right-hand alternative')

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
    rival = max(add(Y,extra) for Y in sets if Y!=B)
    check(rival<best, 'unresolved alternative on the right')
    # Bounding the chosen columns individually could still allow
    # another left antichain. Certify the conditional weights together.
    combined = {i:gain[i]+sum(h[i,j] for j in B) for i in left}
    value,_ = optimum('conditional',combined)
    check(value == sum(combined[i] for i in A) and base == sum(gain[i] for i in A),
          'selected left set no longer optimal')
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
                          trees=price+f+g+k,priced=int(name in ('anchors','five','six','priced'))))
        for part,ids in (('left',X),('right',Y),('anchor',anchors)):
            for i in ids:
                selected.append(dict(panel=name,part=part,state=i,image=menu[i]['image']))
    if label=='K':
        build('anchors',(),())
        build('five',(),RIGHT[:5])
        build('six',(),RIGHT)
        build('priced',ALIASES,RIGHT)
    else:
        former = table(src/'U-candidates.tsv')
        old = [int(v['state']) for v in records(src/'selected.tsv')
               if v['panel']=='full' and v['part']=='left' and int(v['state']) not in NINE]
        watched = {former[i]['mask'] for i in old}
        mapped = [i for i in left if masks[i] in watched]
        check(len(old)==223 and {masks[i] for i in mapped}==watched,'missing old span')
        build('mapped',mapped,())
        # A single left state suffices to beat the marginal of every
        # other singleton, even after granting all their interactions.
        check(gain[29645]>max(gain[i]+sum(h[i,k] for k in right) for i in left if i!=29645),
              'wrong best single left')
        conditional = {j:gain[j]+h[29645,j] for j in right}
        check(max((sum(conditional[j] for j in Y),Y) for Y in sets)[1]==B
              and max(right,key=conditional.get)==33903, 'wrong conditional winner')
        build('pair',(29645,),(33903,))
        build('small',(29645,),B)
    build(label+'-optimum',A,B)
    path = out/f'{label}-selected.tsv'
    if verify:
        check(records(path)==[{k:str(v) for k,v in x.items()} for x in selected], 'wrong projected selection')
    else:
        emit(path,selected)
    bounds = [dict(source=label,left=len(left),right=len(right),pairs=len(h),visited=seen,choices=len(sets),
                   base=base,winning_increment=best,rival_bound=rival)]
    return dict(crossing=panel,duals=[dict(source=label,**c) for c in certificates],optimization=bounds)


if __name__ == '__main__':
    out,src = map(Path,argv[1:])
    for label in ('K','V'):
        results = prepare(out,src,label)
        for t in results['crossing']+results['optimization']:
            print(' '.join(k+'='+('%.12g'%v if isinstance(v,int) else v) for k,v in t.items()))
