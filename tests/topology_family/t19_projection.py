"""Audit the full set of conditional site masks and shortest distinguishing words."""
from argparse import ArgumentParser
from collections import defaultdict
from functools import lru_cache
from hashlib import sha256
from itertools import combinations
from pathlib import Path

from a15_founder import check,table
from a15_founder_native import read
from t18_policy import decode, viable
from t19_replan import Projection, solve, frames, merged
from t19_verify import ALL
from t18_walk import Alignment


def separator(pool,span):
    edges=defaultdict(dict)
    for k,options in pool.rules.items():
        for a,b in options:
            for x,y in ((a,b),(b,a)):
                dest=edges[x].setdefault(y,k)
                check(dest==k,"multiple parent outcomes")
    @lru_cache(None)
    def paths(x,y):
        if pool.classes[x]==pool.classes[y]:
            return None
        a,b=edges[x],edges[y]
        first=a.keys()^b.keys()
        if first:
            return (min(first),)
        paths_below=[(j,)+p for j in a if (p:=paths(a[j],b[j]))]
        return min(paths_below,key=lambda path:(len(path),path))
    rows=[(len(p),p,x,y) for x,y in combinations(sorted(k for k in pool.rules if k[0]==span),2)
          if (p:=paths(x,y))]
    n,path,x,y=min(rows)
    def allowed(state):
        for j in path:
            if j not in edges[state]:
                return False
            state=edges[state][j]
        return True
    check(allowed(x)!=allowed(y),"invalid rejection path")
    return n,path,x,y,allowed(x)


def full(e,records,panel,out):
    project=Projection(e)
    queries=[]
    projections={}
    for row in records:
        split,=decode(e,bytes.fromhex(row["id"]))
        floor,forced,central=project.split(split)
        check((int(row["floor"]),int(row["fixed"]),row["central"])==
              (floor,forced,sha256(central.encode()).hexdigest()),"unreproducible site projections")
        projections[row["id"]]=(floor,forced,central)
        if int(row["separation"]):
            _,group,step,variant=row["version"].split("-")
            # This receipt explicitly replays the common purchase chart.
            check(step=="0" and variant=="0","additional later separator needs a versioned prefix")
            tape=dict(frames(e,out,panel,int(group)))
            pooled=solve(e,merged(tape[0]))
            k,p,x,y,success=separator(pooled,split[0])
            check(k==int(row["separation"]),"incorrect minimum length")
            fmt=lambda v: "/".join(format(q,"x") for q in v)
            queries.append([row["version"],row["id"],k,fmt(x),fmt(y),int(success),",".join(map(fmt,p))])
    project.split.cache_clear()
    table(out/panel/"positions.tsv","column position",enumerate(
        [j for j,c in enumerate(e.columns,1) if len(set(c))>1],1))
    table(out/panel/"projections.tsv","id floor fixed allowed",
          [[s,*p] for s,p in sorted(projections.items())])
    return queries,len(projections),project.base


def run(root,out,publish):
    audit,words=[],[]
    for panel in ALL:
        records=read(out/panel/"rights.tsv")
        tests,n,base=full(Alignment(root,panel),records,panel,out)
        audit.append([panel,len(records),n,base,max(int(x["floor"]) for x in records),
                      sum(int(x["floor"])>int(x["pooled"]) for x in records),len(tests)])
        words.extend(tests)
    table(out/"separators.tsv","version id length x y x_accepts word",words)
    table(publish/"t19-projections.tsv","panel rows distinct base strongest over_pooled words",audit)


if __name__=="__main__":
    cli=ArgumentParser(description=__doc__)
    for x in ("source","out","publish"):
        cli.add_argument(x,type=Path)
    opt=cli.parse_args()
    run(opt.source,opt.out,opt.publish)
