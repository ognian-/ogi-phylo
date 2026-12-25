"""Many simultaneously omitted components, physical witnesses and exact counts."""
from hashlib import sha256
from math import isqrt
from pathlib import Path
import sys
from time import process_time_ns

from optimal import check
from s31_census import save
from s32_separator_cases import Case,data
from s34_separator_lab import Panel, Lab, tree_key
from s35_separator_pair import Pair


def problem(shape,m):
    parents = tuple(range(m-1)) if shape=="path" else tuple((j-1)//2 for j in range(1,m))
    rows = data(parents)
    model = Pair(rows)
    # S34 signature order can permute the numbering of bags.
    ids = {next(iter(model.own[i][1])).bit_length()//2:i for i in range(m)}
    check(len(ids)==m and ids[0]==0,"bag indexing")
    depth = [0]*m
    for i,p in enumerate(parents,1):
        depth[i] = depth[p]+1
    hop = isqrt(m) if shape=="path" else max(2,m.bit_length()//2)
    connectors = {model.edge[ids[j]] for j in range(1,m) if not depth[j]%hop}
    here = sum(1<<(2*j) for j,d in enumerate(depth) if d<hop)
    edge = model.edge[ids[max(1,hop//2) if shape=="path" else 1]]
    a,b = here&edge,here&~edge
    missing = set(model.marks)-connectors
    yield model,"fixed",a,b,connectors,missing
    weak = {e for j,e in enumerate(sorted(missing)) if e!=edge and j%4}
    yield model,"partial",a,b,connectors,weak
    # Embed the six-tip, two-pair obstruction. The branch from bag 1
    # into its first child is a single third-region port in the core.
    y = 2 if shape=="path" else 3
    boundary = {model.edge[ids[j]] for j in range(2,m) if parents[j-1]<=1}
    boundary |= connectors
    yield model,"blocked",7,model.edge[ids[y]],boundary,set(model.marks)-boundary


def components(model,present,absent):
    # Number of nonsingleton forced-omission components guaranteed to
    # be distinct even after any optional edges are also omitted.
    roots = [0]*model.m
    seen = set()
    for i,e in enumerate(model.edge[1:],1):
        roots[i] = i if e in present else roots[model.parent[i]]
        if e in absent:
            seen.add(roots[i])
    return len(seen)


def run(dest,results,tool):
    lab = Lab(tool,dest,results,"piece")
    records,clock = [],[]
    for shape in ("path","binary"):
        for m in (8,16,32,64,128,256,512,1024):
            for model,tag,a,b,on,off in problem(shape,m):
                name = f"{shape}-{m}"
                cond = dict(present=on,absent=off)
                if tag=="fixed":
                    z = Panel(dest,results,name,generated=Case(name,model.rows))
                begin = process_time_ns()
                d = model.decide(a,b,**cond)
                decided = process_time_ns()
                tree = model.witness(a,b,**cond) if d else ()
                witness = process_time_ns()
                if d:
                    z.verify(tree,a,b,on,off)
                start = process_time_ns()
                tab = [model.support(a,b,bits,**cond) for bits in (3,5,6,7)]
                signed = process_time_ns()-start
                values = [x for x,v in tab]
                work = sum(v for x,v in tab)
                r = lab.run(z,tag,a,b,show=on,hide=off)
                check((r.total==values[-1]) and (bool(d)==all(values[:3])==bool(r.total)==(tag!="blocked")),
                      "large conditional support")
                check(tag!="blocked" or sum(bool(x) for x in values[:3])==2,"not a two-pair obstruction")
                bins = components(model,on,off)
                stamp = sha256(tree_key(tree).encode()).hexdigest() if tree else "-"
                records.append((name,tag,model.n,model.score,len(on),len(off),bins,
                                f"{a:x}",f"{b:x}",d.reason,d.core.bit_count(),d.open_label,
                                d.pivots.bit_count(),*values,work,r.attempts,r.ranges,len(r.trees),stamp,r.digest))
                clock.append((name,tag,decided-begin,witness-decided,signed,lab.clock[-1][-1]))
            print(shape,m,"verified",flush=True)
    save(dest/"s35-separator-large.tsv",
         "case test tips score shown hidden forced_pieces a b decision core waivable pivots ab au bu join "
         "signed_visits native_attempts native_ranges probes direct_sha256 native_sha256",records)
    save(dest/"s35-separator-time.tsv",
         "case test decision_cpu_ns construct_cpu_ns four_signed_cpu_ns native_wall_ns",clock)


if __name__=="__main__":
    run(*map(Path,sys.argv[1:]))
