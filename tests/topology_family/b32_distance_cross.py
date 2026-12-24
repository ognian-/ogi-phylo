"""Price simultaneous changes to crossing clades.

All offers on one side of the menu are disjoint from all on the other.
Within each side, choose spans which cross pairwise. No tree can visit
more than one selected state per side, so the exact increment has only
linear and quadratic terms. A weighted antichain relaxes the additional
constraint excluding disjoint clades within a side.
"""
from collections import defaultdict
from itertools import combinations
from pathlib import Path
from sys import argv

from b20_distance_report import check, emit, records
from b28_distance_report import numbers
from b29_distance_report import table

NINE = (17068,19014,19863,20620,20679,20728,20291,20509,20718)
RIGHT = (13529,28427,28502,28512,28527,28531)
ANCHORS = (1600,8130,28935)


def flow(weights, links):
    # Weighted Dilworth reduction. Each copy of a span can participate
    # once on the left and once on the right. Flows are Python integers.
    n = len(weights)
    size = 2*n+2
    source,sink = 2*n,2*n+1
    total = sum(weights)
    rows = [[] for _ in range(size)]
    adjacent,capacity = [],[]

    def edge(u,v,c):
        rows[u].append(len(adjacent))
        rows[v].append(len(adjacent)+1)
        adjacent.extend([v,u])
        capacity.extend([c,0])

    for i,w in enumerate(weights):
        edge(source,i,w)
        edge(i+n,sink,w)
    for i,j in links:
        if weights[i] and weights[j]:
            edge(i,j+n,total+1)

    def push(i,limit):
        if i == sink:
            return limit
        while index[i] < len(rows[i]):
            e = rows[i][index[i]]
            j = adjacent[e]
            if capacity[e] and level[j] == level[i]+1:
                f = push(j,min(limit,capacity[e]))
                if f:
                    capacity[e] -= f
                    capacity[e^1] += f
                    return f
            index[i] += 1
        return 0

    while True:
        level = [-1]*size
        level[source] = 0
        queue = [source]
        for i in queue:
            for e in rows[i]:
                j = adjacent[e]
                if capacity[e] and level[j] < 0:
                    level[j] = level[i]+1
                    queue.append(j)
        if level[sink] < 0:
            break
        index = [0]*size
        while push(source,total):
            pass
    cut = [i for i in range(n) if weights[i] and level[i]>=0>level[n+i]]
    witness = [(adjacent[e^1],adjacent[e]-n,capacity[e^1])
               for e in range(4*n,len(adjacent),2) if capacity[e^1]]
    return cut,witness


def crosses(a,b):
    return bool(a & b) and a & b not in (a,b)


def choices(right,masks):
    def visit(items,chosen):
        yield chosen
        for j,i in enumerate(items):
            yield from visit([k for k in items[j+1:] if crosses(masks[i],masks[k])],chosen+(i,))
    return list(visit(right,()))


def replay(path,menu,costs,left,right,interaction):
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
            if i in costs or i in ANCHORS:
                check(menu[i]['mask']==int(span,16) and menu[i]['inside']==n, 'wrong menu identity')
            if i in ANCHORS:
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


def data(out):
    menu = table(out/'U-candidates.tsv')
    costs = {v['state']:v for v in map(numbers,records(out/'U-costs.tsv'))}
    masks = {i:menu[i]['mask'] for i in costs}
    left = sorted(i for i,x in masks.items() if x & masks[17068])
    right = sorted(i for i,x in masks.items() if x & masks[28502])
    check(len(left)==1757 and len(right)==len({masks[i] for i in right})==26
          and set(left+right)==costs.keys()
          and all(not masks[i] & masks[j] for i in left for j in right), 'wrong two-sided menu')
    rows = records(out/'interactions.tsv')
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


def prepare(out,verify=False):
    menu,costs,masks,left,right,h,seen = data(out)
    replay(out/'first/25818-all.tsv',menu,costs,left,right,h)
    groups = defaultdict(list)
    for i in left:
        groups[masks[i]].append(i)
    spans = sorted(groups)
    links = [(i,j) for i,a in enumerate(spans) for j in range(i+1,len(spans)) if a&spans[j] == a]
    gain = {i:c['added_last'] for i,c in costs.items()}
    sets = choices(right,masks)
    check(len(sets)==8548,'missing right-hand alternative')

    # A flow is only a way to find the witness. The checker uses its
    # nonnegative edge amounts and the antichain directly, with no search.
    witnesses,primal = defaultdict(list),defaultdict(list)
    if verify:
        for v in records(out/'flow.tsv'):
            witnesses[v['purpose']].append(tuple(int(v[k]) for k in ('lower','upper','amount')))
        for v in records(out/'cuts.tsv'):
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
    check(rival<best and B==RIGHT, 'unresolved alternative on the right')
    # Bounding the six chosen columns individually could still allow
    # another left antichain. Certify the conditional weights together.
    combined = {i:gain[i]+sum(h[i,j] for j in B) for i in left}
    value,_ = optimum('conditional',combined)
    check(value == sum(combined[i] for i in A) and base == sum(gain[i] for i in A),
          'selected left set no longer optimal')
    if verify:
        check(set(witnesses)==set(primal)==set(ordered),'stray flow or antichain')
    else:
        emit(out/'flow.tsv',[dict(purpose=tag,lower=i,upper=j,amount=c) for tag in ordered
                             for i,j,c in witnesses[tag]])
        emit(out/'cuts.tsv',[dict(purpose=tag,group=i) for tag in ordered for i in primal[tag]])

    # With at most nine exact left states, the largest possible uplift
    # on any omitted state still leaves it below every chosen state.
    retained = min(gain[i] for i in NINE)
    outside = max(gain[i]+sum(h[i,j] for j in right) for i in left if i not in NINE)
    check(retained>outside and set(NINE)<=set(A)
          and all(crosses(masks[i],masks[j]) for i,j in combinations(NINE,2)), 'unstable top nine')
    nine = {j:sum(h[i,j] for i in NINE) for j in right}
    check(max((add(Y,nine),Y) for Y in sets)[1] == B
          and max((add(Y,nine),Y) for Y in sets if len(Y)<=1)[1] == (28502,), 'changed capped winner')

    price = costs[NINE[0]]['anchor_total']
    panel,selected = [],[]
    for name,X,Y in [('priced',NINE,(28502,)),('nine',NINE,B),('full',A,B)]:
        f,g,k = sum(gain[i] for i in X),sum(gain[j] for j in Y),sum(h[i,j] for i in X for j in Y)
        panel.append(dict(panel=name,left_states=len(X),left_spans=len({masks[i] for i in X}),
                          right_states=len(Y),anchors=price,left=f,right=g,interaction=k,
                          trees=price+f+g+k,priced=int(name=='priced')))
        for part,ids in (('left',X),('right',Y),('anchor',ANCHORS)):
            for i in ids:
                selected.append(dict(panel=name,part=part,state=i,image=menu[i]['image']))
    path = out/'selected.tsv'
    if verify:
        check(records(path)==[{k:str(v) for k,v in x.items()} for x in selected], 'wrong projected selection')
    else:
        emit(path,selected)
    bounds = [dict(left=len(left),right=len(right),pairs=len(h),visited=seen,choices=len(sets),
                   smallest_nine=retained,largest_omitted_bound=outside,base=base,
                   winning_increment=best,rival_bound=rival)]
    return dict(crossing=panel,duals=certificates,optimization=bounds)


if __name__ == '__main__':
    prepare(Path(argv[1]))
