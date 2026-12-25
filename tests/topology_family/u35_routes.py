"""Exact SPR routes for the U34 stall. Use the complete low-score set offline."""
from argparse import ArgumentParser
from collections import Counter
from pathlib import Path
from campaign import table
from optimal import check
from u29_region import encode, pair
from u30_oracle import decode
from u30_run import rows
from u31_windows import Local
from u31_spr import regrafts
from u32_check import move_set
from u34_follow import follow
from u35_band import CASE, original
from u35_inputs import A34
from u35_stall import features, matches


def parse(masks,r):
    # Oracle bit 0 is the extra tip. Orient each unrooted split towards
    # its opposite shore and convert to physical clade masks.
    pool={m:(m,) for m in r.tips}
    for m in sorted([((v>>1)^r.all if v&1 else v>>1) for v in masks]+[r.all]):
        a,b=[x for x in pool if x&m==x]
        pool[m]=pair(pool.pop(a),pool.pop(b))
        check(pool[m][0]==m,"ambiguous split")
    return pool[r.all]


def distance(start,graph,allowed):
    queue=[start]
    dist={start:0}
    for t in queue:
        for x in graph[t]:
            if x in allowed and x not in dist:
                dist[x]=dist[t]+1
                queue.append(x)
    return dist


def constrained(start,graph,targets,goal):
    for k,name in enumerate(("clades","rules")):
        features0=targets[start][k]
        for policy in ("retain_seed","nondecreasing","retain_each"):
            queue=[start]
            depth={start:0}
            for x in queue:
                a=targets[x][k]
                for y in graph[x]:
                    b=targets[y][k]
                    ok={"retain_seed":features0<=b,"nondecreasing":len(a)<=len(b),"retain_each":a<=b}
                    if ok[policy] and y not in depth:
                        depth[y]=depth[x]+1
                        queue.append(y)
            yield name,policy,len(queue),depth.get(goal,"-")


def build(data,root,out,replay):
    r=Local(original(data))
    costs={}
    for line in (root/"band.txt").read_text().splitlines():
        p,*masks=map(int,line.split())
        t=parse(masks,r)
        check(t not in costs and r.price(t)==p<=118,"literal name")
        costs[t]=p
    check(len(costs)==int((root/"band.bill").read_text().split()[2]),"missing labels")
    goal,=(t for t,v in costs.items() if v==116)
    neutral={t for t,v in costs.items() if v==117}
    graph={t:regrafts(t)&costs.keys() for t in costs}
    check(all(t in graph[y] for t,v in graph.items() for y in v),"directed SPR")
    back=distance(goal,graph,costs)
    print("tiers",Counter(costs.values()),"reachable",len(back),flush=True)
    stats,paths,levels,components,moves,limits=[],[],[],[],[],[]
    targets={t:tuple(a&b for a,b in zip(features(t),features(goal))) for t in costs}
    unseen=neutral.copy()
    while unseen:
        part=distance(min(unseen),graph,neutral)
        unseen-=part.keys()
        components.append((encode(min(part)),len(part),sum(goal in graph[v] for v in part),
                           sum(len(graph[v]-neutral-{goal}) for v in part),
                           min((back[v] for v in part if v in back),default="-"),
                           *(max(matches(v,goal)[j] for v in part) for j in (0,1))))
    table(out/"u35-components.tsv","first size lowering rising distance clades rules",components)
    print("components",Counter(z[1] for z in components),flush=True)
    for allowance,book in ((18,"u34-follow"),(54,"u34-long")):
        old=next(z for z in rows(data/A34/f"unified/{book}.tsv") if z["region"]==CASE and z["queue"]=="refund")
        if replay:
            z,logs=follow(r,False,allowance)
            check(tuple(map(str,z))==tuple(old[k] for k in
                "entry fee projection visits priority_reads rounds known extra cap tree".split()),"U34 path")
        start=decode(old["tree"],r.all)
        limits.extend((allowance,*v) for v in constrained(start,graph,targets,goal))
        part=distance(start,graph,neutral)
        improving=[v for v in part if goal in graph[v]]
        check(not improving and start in back,"different barrier")
        forward=distance(start,graph,costs)
        d=back[start]
        shortest={x for x in forward if forward[x]+back[x]==d}
        layers=[sorted(x for x in shortest if forward[x]==i) for i in range(d+1)]
        ways={start:1}
        for i,layer in enumerate(layers):
            for x in layer:
                if i:
                    ways[x]=sum(ways[y] for y in graph[x]&shortest if forward[y]==i-1)
            mandatory=[set.intersection(*(features(x)[k] for x in layer))&features(goal)[k] for k in (0,1)]
            levels.append((allowance,i,len(layer),sum(ways[t] for t in layer),
                           *(sum(costs[x]==v for x in layer) for v in (116,117,118)),
                           *(f(matches(x,goal)[j] for x in layer) for j in (0,1) for f in (min,max)),
                           ",".join(map(str,sorted(mandatory[0]))) or "-",
                           ",".join("/".join(map(str,t)) for t in sorted(mandatory[1])) or "-"))
        # Record all first steps of shortest routes and a deterministic full path.
        for x in layers[1]:
            moves.append((allowance,encode(x),costs[x],*matches(x,goal)))
        current=start
        for i,layer in enumerate(layers):
            if i:
                y=min(graph[current]&set(layer))
                check(y in move_set(current),"edge verification")
                current=y
            paths.append((allowance,i,encode(current),costs[current],*matches(current,goal)))
        freq=[Counter(f for x in part for f in features(x)[k]) for k in (0,1)]
        missing=[features(goal)[k]-freq[k].keys() for k in (0,1)]
        stats.append((allowance,encode(start),*matches(start,goal),len(part),
                      *(max(matches(x,goal)[k] for x in part) for k in (0,1)),
                      *(len(a) for a in missing),len(improving),118,d,ways[goal],len(layers[1])))
        print(*stats[-1],flush=True)
    table(out/"u35-constraints.tsv","Q feature policy reachable distance",limits)
    table(out/"u35-routes.tsv","Q seed clades rules plateau max_clades max_rules absent_clades absent_rules exits peak distance paths first",stats)
    table(out/"u35-layers.tsv","Q step names prefixes score116 score117 score118 minC maxC minR maxR mandatory_clades mandatory_rules",levels)
    table(out/"u35-escapes.tsv","Q step tree price clades rules",paths)
    table(out/"u35-first-moves.tsv","Q tree price clades rules",moves)
    table(out/"u35-band.tsv","score names undirected_edges cross_down connected_to_winner",
          ((v,len(part),sum(len(graph[x]&part) for x in part)//2,
            sum(costs[y]<v for x in part for y in graph[x]),len(back.keys()&part))
           for v in sorted(set(costs.values())) for part in [{t for t,k in costs.items() if v==k}]))


if __name__=="__main__":
    p=ArgumentParser(description=__doc__)
    for name in ("data","root","out"):
        p.add_argument(name,type=Path)
    p.add_argument("--replay",action="store_true")
    a=p.parse_args()
    build(a.data,a.root,a.out,a.replay)
