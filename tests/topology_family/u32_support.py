"""Exact frequencies of physical rules on the unrooted centroid chart."""
from argparse import ArgumentParser
from collections import Counter
from hashlib import sha256
from pathlib import Path

from campaign import table
from optimal import brute, check
from s32_cores import joint_index
from u29_region import encode, leaves, nodes, productions
from u30_run import rows
from u30_suffix import expand, trace
from u31_check import collect, ints
from u31_windows import Local, shuffle
from u32_blocks import Screened
from u32_center import Center, orient
from u32_inputs import HEAD, PANELS, synthetic


def support(lines,heads,ua):
    """Treat the artificial root as an edge, every other join as a vertex."""
    all_tips = 2*ua-1
    inside = {}
    for j,m,n,edges in lines:
        check(j==len(inside)+1 and n>0 and 0<m<=all_tips,"bad node")
        children = [] if edges=="-" else [tuple(map(int,z.split("/"))) for z in edges.split(",")]
        check(bool(children)==(m.bit_count()>1) and len(set(children))==len(children),"bad rules")
        for a,b in children:
            check(a in inside and b in inside and not inside[a][0]&inside[b][0]
                  and inside[a][0]|inside[b][0]==m,"bad join")
        check(n==(sum(inside[a][1]*inside[b][1] for a,b in children) if children else 1),"bad inside")
        inside[j] = (m,n,children)
    root = int(heads)
    check(root==len(lines) and inside[root][0]==all_tips,"bad root")
    count = inside[root][1]
    outside = Counter({root:1})
    rules,clades = Counter(),Counter()
    for j,(m,n,children) in reversed(inside.items()):
        check(outside[j]>0,"dead rule")
        for a,b in children:
            x,nx,_ = inside[a]
            y,ny,_ = inside[b]
            mult = outside[j]*nx*ny
            outside[a] += outside[j]*ny
            outside[b] += outside[j]*nx
            if j!=root:
                left,right = sorted(z for z in (x,y,all_tips^m) if not z&ua)
                rules[left,right] += mult
                clades[left|right] += mult
    for bit in leaves(ua-1):
        clades[bit] = count
    check(clades[ua-1]==count and max(clades.values())==count and
          sum(rules.values())==count*(ua.bit_length()-2),"wrong total")
    return clades,rules


def signature(clades,rules):
    return sha256(repr((sorted(clades.items()),sorted(rules.items()))).encode()).hexdigest()


def walk(src,dest):
    report = []
    for group in (*PANELS,"challenge","challenge/larger"):
        where = src/group
        for tag in (("center","blocks") if group=="challenge" else ("center",)):
            charts = collect(where/(tag+"-dag.tsv"),lambda r:r["region"])
            for z in rows(where/(tag+".tsv")):
                if z.get("status","complete")!="complete":
                    continue
                name = z["region"]
                lines = [(*ints(row,"node mask count"),row["edges"]) for row in charts[name]]
                ua = (lines[-1][1]+1)//2
                clades,rules = support(lines,z["roots"],ua)
                members = {orient(t,ua) for t in expand(lines,z["roots"],2*ua-1)}
                check(len(members)==int(z.get("trees",z.get("count"))) and
                      rules==Counter((a,b) for t in members for m,a,b in productions(t)) and
                      clades==Counter(v[0] for t in members for v in nodes(t)),"physical mismatch")
                report.append((group,name,tag,len(members),len(lines),len(clades),len(rules),signature(clades,rules)))
    table(dest/"u32-support.tsv","group region chart trees nodes clades rules signature",report)


def panels(src):
    for z in rows(src/"s32-core-small.tsv"):
        yield "small",[z["ua"]+z["tips"]]
    for n in range(7,13):
        yield "flat",["A"*(n+1)]
        yield "singleton",["A"*(n//2)+"C"*(n-n//2)+"G"]
        yield "balanced",[("ACGT"*4)[:n+1]]
    yield "floor",["AACCG","AACCA"]
    yield "incompatible",["AACC","ACAC"]
    yield "overlap",["AACCGG","ACACGG"]
    yield "ternary",["AAACCCGG","ACGACGAC"]


def bridge(src,dest):
    report = []
    for k,(panel,columns) in enumerate(panels(src)):
        ua,*tips = map("".join,zip(*columns,strict=True))
        n = len(tips)
        f = joint_index(ua,tips)
        status = "outside" if f is None else ("empty" if not f.count else "exact")
        truth = None
        if n<=7:
            best,truth = brute(ua,tips)
            count = len(truth)
            if status=="exact":
                check(f.score==best and f.count==count,"wrong floor")
        else:
            check(status=="exact","large count needs an independent index")
            best,count = f.score,f.count
        name = f"support-{k}"
        raw = synthetic(name,panel,ua,tips,encode(shuffle(n,"U32/"+name)))
        r = Local(dict(zip(HEAD.split(),raw,strict=True)))
        prior = None
        for cls in (Center,Screened):
            engine = cls(r,r.score,216*r.quota)
            root, = engine.solve_center()
            check(root.cost==best and root.count==count,"wrong chart")
            lines,heads = trace([root])
            clades,rules = support(lines,heads,engine.ua)
            check(prior is None or prior==(clades,rules),"different marginals")
            prior = clades,rules
            if truth is not None:
                names = {tuple(sorted(v[0] for v in nodes(orient(t,engine.ua)) if len(v)>1))
                         for t in expand(lines,heads,engine.r.all)}
                check(len(names)==count and names==truth,"different tree set")
            if status=="exact" and cls==Center:
                # Check all nonzero keys. Equality of global totals also
                # proves there is no missing positive support.
                if panel=="flat":
                    from s32_cores import double
                    for (x,y),hits in rules.items():
                        check(hits==double(x.bit_count())*double(y.bit_count())*
                              double(n-(x|y).bit_count()+1),"free rule support")
                else:
                    for (x,y),hits in rules.items():
                        check(f.rule(x,y)==hits,"wrong joint frequency")
                for x,hits in clades.items():
                    check(f.support(x)==hits,"wrong clade frequency")
            report.append((k,panel,"/".join(columns),n,status,cls.__name__,r.score,best,count,
                           engine.meter.total(),len(lines),len(clades),len(rules),signature(clades,rules)))
        print(k,panel,n,count,len(rules),flush=True)
    table(dest/"u32-bridge.tsv","id panel columns n index chart start optimum count joins nodes clades rules signature",report)


if __name__=="__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("unified",type=Path)
    p.add_argument("insertion",type=Path)
    p.add_argument("dest",type=Path)
    a = p.parse_args()
    a.dest.mkdir()
    walk(a.unified,a.dest)
    bridge(a.insertion,a.dest)
