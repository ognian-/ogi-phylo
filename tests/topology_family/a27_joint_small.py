"""Literal topology and subset controls for both-side graph certificates."""
from itertools import combinations_with_replacement
from random import Random

from a19_d2_small import all_trees,literal
from a23_joint_mixed import check
from a27_joint_edges import Oracle,events,completions
from a27_joint_zero import maximum,supports


def triangles():
    n,side,colors = 7,15,(0x33,0x35,0x53)
    probes = [(j,[1 if c>>k&1 else 2 for k in range(n+1)],[side] if j<=3 else [])
              for j,c in enumerate([side]*3+list(colors),1)]
    row = dict(parts=[(127,[1<<i for i in range(n)])],probes=probes,events=[(127,[(side,3)])])
    graph = Oracle(events(row,127,set()))
    check(graph.prove([1,2])[0] is None,'unrecognized triangle')
    check(graph.prove([1,2,3])[0]==(1,2,3),'overspent cover')
    limited = Oracle(events(row,127,{4}))
    check(limited.prove([1,2])[0]==(1,2),'ignored reservation')
    seen = hits = tight = 0
    for t in all_trees(127,set()):
        seen += 1
        cuts = set()
        scores = [literal((t,n),c,c^255,cuts)[0]for c in colors]
        if side not in cuts:
            continue
        hits += 1
        extra = sum(max(0,v-2)for v in scores)
        check(extra>=2,'literal underpayment')
        tight += extra==2
        for c,v in zip(colors,scores):
            if v<=2:
                for x in (side,side^255):
                    check(cuts & completions(n,x,c,c^255),'missing side completion')
    check(seen==10395 and hits==225 and tight,'triangle test size')
    print('literal',seen,'trigger',hits,'tight',tight)


def covers():
    edges = list(combinations_with_replacement(range(4),2))
    offers = {j:[(0,[{e}],set())]for j,e in enumerate(edges)}
    solver = Oracle(offers)
    for mask in range(1<<len(edges)):
        graph = [e for j,e in enumerate(edges)if mask>>j&1]
        best = min(v.bit_count()for v in range(16)
                   if all(v>>x&1 or v>>y&1 for x,y in graph))
        check(solver.cover(mask)==best,'wrong incidence cover')
    print('four-vertex graphs',1<<len(edges))


def grants():
    rng = Random(3427)
    universe = [i for i in range(31) if i.bit_count()>1]
    observed = []
    for t in all_trees(31,set()):
        shown = set()
        literal(t,1,30,shown)
        observed.append(shown)
    for trial in range(50):
        sites = {s:rng.sample(universe,rng.randrange(1,4)) for s in range(6)}
        sites[6] = sites[1]
        exact = max(sum(bool(set(c)&t)for c in sites.values())for t in observed)
        check(maximum(sites)==exact,'credit maximum')
        check(any(supports(sites,exact)) and not any(supports(sites,exact+1)),'last support')
    print('grant systems',trial+1,'trees each',len(observed))


if __name__=='__main__':
    triangles()
    covers()
    grants()
