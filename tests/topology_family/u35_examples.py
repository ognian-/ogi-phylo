"""Replay the small U35 obstructions directly from the checkout.

With no arguments this builds an isolated C++20 chart and tests the first
instances and all their one-step deletions. The larger archive is optional.
"""
from argparse import ArgumentParser
from collections import Counter
import os
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

from campaign import table
from optimal import check
from u29_oracle import catalogue
from u29_region import PUB, encode, nodes, productions, project
from u30_oracle import decode
from u30_run import rows
from u31_shrink import local, probe
from u31_windows import HEAD, Local
from u32_check import move_set
from u32_inputs import synthetic
from u32_support import support
from u34_walk import CHARGES, native
from u35_census import text
from u35_core import build
from u35_temporal import rules
from u35_walk import solve

HERE = Path(__file__).resolve().parent
PUBLISHED = PUB/"A35-B35"


def raw(z):
    row=synthetic("example","tiny",z["ua"],z["tips"].split(","),z["start"])
    return dict(zip(HEAD.split(),row,strict=True))


def clades(t):
    return {k[0] for k in nodes(t) if k!=t and len(k)>1}


def inspect(folder,source,r,journal):
    """Enumerate independent NNI neighbors by replacing exactly one split."""
    kind=source["test"]
    if r.size<3:
        return None
    original=r.size==int(source["n"]) and r.width==int(source["width"])
    costs={t:r.price(t) for t in sorted(catalogue(r.size))}
    best=min(costs.values())
    start=r.start
    winners=sum(v==best for v in costs.values())
    if original:
        check((costs[start],best,winners)==tuple(int(source[f]) for f in ("initial","optimum","winners")),
              "incorrect label")
    def ring(t):
        here=clades(t)
        return [v for v in costs if len(here-clades(v))==1]
    fan=ring(start)
    check(len(fan)==2*(r.size-2),"NNI fan")
    def log(i,label,t,fee,detail):
        if original:
            journal.append((kind,r.size,r.width,i,label,encode(t),costs[t],fee,detail))

    if kind in ("seed","budget"):
        last=ans=None
        for k in range(len(fan)+1):
            history=[start]+fan[:k]
            t=min(history,key=costs.get)
            visited=set(history+ring(t))
            end=min(costs[x] for x in visited)
            bill=len(visited)*r.size
            limit=(1+k+len(fan))*r.size
            check(bill<=limit,"NNI reserve")
            spr=move_set(t)|{t}
            next_score=min(costs[x] for x in spr)
            next_fee=len(set(history)|spr)*r.size
            log(k,"scan",t,bill,text([limit,end,next_score,next_fee]))
            if (ans is None and last and costs[t]<last[0] and end>last[1] and
                    (kind=="seed" or bill>last[2])):
                ans=text([k,*last,costs[t],end,bill])
            last=(costs[t],end,bill)
        return ans
    if kind in ("clade","rule"):
        if r.size<4:
            return None
        x=local(raw_for(r),tuple(range(r.size-1)),tuple(range(r.width)))
        probe={v:x.price(v) for v in catalogue(x.size)}
        hits=[v for v in probe if probe[v]==min(probe.values())]
        meta,c,lines,_=solve(folder,x,0,x.score,100000)
        check(meta["count"]==len(hits) and meta["price"]==min(probe.values()),"projected optimum")
        fc,fr=support(lines,str(len(lines)),x.all+1)
        check(fc==Counter(k[0] for t in hits for k in nodes(t)) and
              fr==Counter((a,b) for t in hits for _,a,b in productions(t)),"projected supports")
        weights=[]
        for t in fan:
            p=project(t,(x.all,))
            weights.append(sum(fc[m] for m in clades(p)) if kind=="clade" else
                           sum(fr[a,b] for _,a,b in productions(p)))
        fee=x.size+c
        refund=min(len(fan),1+fee//r.size)
        blind=min(costs[t] for t in [start]+fan[:refund])
        for k,(t,w) in enumerate(zip(fan,weights,strict=True)):
            log(k,kind,t,fee+r.size,text([len(hits),w,refund,blind]))
        if (len(hits)>1 and r.score>best and min(costs[t] for t in fan)==best and
                all(w<max(weights) or costs[t]>=r.score for w,t in zip(weights,fan,strict=True))):
            return text([len(hits),*weights])
        return None

    def fill(t,method,strict=False,budget=100000):
        z,c,lines,_=solve(folder,r,method,costs[t],budget,strict)
        if lines:
            check(z["count"]==winners and z["price"]==best,"wrong filled family")
            if not strict and (folder/"native").is_file():
                ref,old=native(folder/"native",r,"cover" if method else "plain",costs[t],budget)
                check(lines==old and c==sum(ref[k] for k in CHARGES.split()),"prior solver disagreed")
        return z,c
    if kind=="certify":
        if r.score!=best or best<=r.lower:
            return None
        _,c=fill(start,0)
        z,total=fill(start,0,True)
        proof=z["proof_fee"]
        stop,_=fill(start,0,True,c)
        log(0,"direct",start,c,str(winners))
        log(1,"strict",start,total,text([proof,c,stop["empty"],stop["count"]]))
        if proof<c<total and stop["empty"] and not stop["count"]:
            return text([proof,c,total])
        return None
    check(kind=="synergy","invalid test")
    t=fan[0]
    if costs[t]>=r.score:
        return None
    charges=[]
    for j,(tree,d,label) in enumerate(((start,0,"direct"),(t,0,"quote"),(start,2,"cover"),(t,2,"both"))):
        z,c=fill(tree,d)
        bill=c+(tree!=start)*r.size
        charges.append(bill)
        log(j,label,tree,bill,text([z["tests"],z["touches"],z["credits"]]))
    if charges[-1]<min(charges[:-1]):
        for j,(tree,d) in enumerate(((start,0),(t,0),(start,2),(t,2))):
            z,_=fill(tree,d,False,charges[-1]-(tree!=start)*r.size)
            check(bool(z["count"])==(j==3),"joint recovery")
        return text([costs[t],*charges])
    return None


def raw_for(r):
    return dict(region=r.name,panel=r.panel,n=r.size,width=r.width,start=encode(r.start),
                above=format(r.above,"x"),tips=",".join(format(x,"x") for x in r.tips.values()))


def temporal(root):
    z,=rows(root/"u35-time-example.tsv")
    r=Local(raw(z))
    def tree(k):
        return decode(z[k],r.all)
    def parse(s):
        return set() if s=="-" else {tuple(map(int,t.split("/"))) for t in s.split(",")}
    def language(pool,m):
        if m.bit_count()==1:
            yield (m,)
            return
        for p,a,b in pool:
            if p==m:
                for x in language(pool,a):
                    for y in language(pool,b):
                        yield (m,x,y)
    base=set(productions(r.start))
    bank,needed=parse(z["bank"]),parse(z["needed"])
    slots=int(z["slots"])
    outcomes=[]
    data=rows(root/"u35-time-history.tsv")
    check(len(data)==8,"temporal history")
    check(len(set([tree(k) for k in ("start","x","y")]))==3 and
          r.size==4 and r.width==1 and len(list(catalogue(3)))==3,"temporal minimum")
    check(min(map(r.price,catalogue(r.size)))==int(z["optimum"]),"global target")
    for j,(free,buy) in enumerate((("x","y"),("y","x"))):
        grants=base.copy()
        paid=set()
        for k,row in enumerate(data[4*j:4*j+4]):
            check(row["stage"]==("grant","buy","release","offer")[k],"history order")
            if k==0:
                grants.update(productions(tree(free)))
            if k==1:
                paid=set(productions(tree(buy)))-grants
            if k==2:
                donor=tree("donor")
                before=set(language(grants|paid,r.all))
                check(donor in before and r.price(donor)==min(map(r.price,before)),"unavailable grant")
                grants.update(productions(donor))
                paid-=grants
            if k==3:
                check(needed==set(productions(tree("request")))-(grants|paid),"wrong quote")
                for name in needed:
                    check(min(map(r.price,language((grants|paid|needed)-{name},r.all)))==int(z["score"]),
                          "unused name")
                ok=len(paid|needed)<=slots
                check(int(row["accepted"])==ok,"room")
                if ok:
                    paid |= needed
            family=list(language(grants|paid,r.all))
            prices=list(map(r.price,family))
            check(set().union(*(set(productions(t)) for t in family))==grants|paid,"dormant rule")
            check(len(set(family))==len(family) and rules(grants|paid)==row["grammar"] and
                  rules(paid)==row["payments"] and paid<=bank and 0<=slots-len(paid)==int(row["room"]) and
                  (j,len(family),min(prices),prices.count(min(prices)))==
                  tuple(int(row[x]) for x in ("side","names","score","winners")),"payment replay")
        outcomes.append(min(prices))
    check(sorted(outcomes)==[int(z["after"]),int(z["score"])] and
          data[1]["grammar"]==data[5]["grammar"] and data[1]["room"]==data[5]["room"] and
          data[1]["payments"]!=data[5]["payments"],"temporal contrast")
    print("temporal",z["tips"],"final prices",*outcomes)

    # Follow-up to T35. Turn the former request into the second donor.
    # The next pair of rules can double the count at the same optimal price.
    x,y=tree("x"),tree("request")
    rx,ry=map(lambda t:set(productions(t)),(x,y))
    menu=base|rx|ry
    bills=[menu-(base|offer) for offer in (rx,ry)]
    check(bills[0]!=bills[1] and all(len(b)==slots for b in bills),"different initial bills")
    def value(g):
        names=list(language(g,r.all))
        costs=list(map(r.price,names))
        return min(costs),costs.count(min(costs))
    requested=set(productions(decode("15,11,3",r.all)))-menu
    check(value(menu)==(r.price(y),1)==(1,1) and len(requested)==2 and
          all(value(menu|{rule})==(1,1) for rule in requested),"count offer")
    free=[slots-len(b-ry) for b in bills]
    answers=[value(menu|requested) if k>=len(requested) else value(menu) for k in free]
    check(free==[2,0] and answers==[(1,2),(1,1)],"wrong count after release")
    print("temporal same score",z["tips"],"final counts",*(n for p,n in answers))


def original_reversal():
    z=rows(PUB/"A31-B31/u31-shrink.tsv")[-1]
    r=Local(raw(dict(z,tips=z["words"])))
    measured=probe(r)
    fields="preserves P PBGP P_SPR PBGP_SPR P_work PBGP_work P_tree PBGP_tree"
    check(tuple(map(str,measured))==tuple(z[k] for k in fields.split()),"U31 reversal")
    print("U31",r.size,r.width,*measured[:7])


def barrier(root,dest):
    """Direct full SPR replay using the second neighborhood implementation."""
    z=next(v for v in rows(root/"u35-spr-examples.tsv") if v["type"]=="unique")
    source=raw(z)
    original=Local(source)
    report=[]
    for j in range(-1,original.size+original.width):
        x=tuple(k for k in range(original.size) if k!=j)
        y=tuple(k for k in range(original.width) if original.size+k!=j)
        r=local(source,x,y)
        costs={t:r.price(t) for t in catalogue(r.size)}
        low=min(costs.values())
        best={t for t,k in costs.items() if k==low}
        price=r.score
        prefix={r.start:None}
        queue=[r.start]
        exits=set()
        for t in queue:
            for v in sorted(move_set(t)):
                if costs[v]<price:
                    exits.add(v)
                elif costs[v]==price and v not in prefix:
                    queue.append(v)
                    prefix[v]=t
        trapped=price>low and not exits
        path=[]
        peak="-"
        if j==-1:
            check(trapped and len(prefix)==2 and price==9 and low==8 and len(best)==1 and
                  encode(min(best))==z["winner"],"lost neutral barrier")
            for limit in range(price+1,max(costs.values())+1):
                pred={r.start:None}
                active=[r.start]
                for t in active:
                    if t in best:
                        peak=limit
                        while t:
                            path.append(encode(t))
                            t=pred[t]
                        break
                    for v in sorted(move_set(t)):
                        if costs[v]<=limit and v not in pred:
                            active.append(v)
                            pred[v]=t
                if path:
                    break
            check(path,"no route")
            print("SPR",r.size,r.width,price,low,"component",len(prefix),"peak",peak,"distance",len(path)-1)
        else:
            check(not trapped,"one deletion retained a suboptimal component")
        kind="original" if j==-1 else "tip" if j<original.size else "site"
        report.append((kind,j+1 if j<original.size else j+1-original.size,price,low,len(best),len(prefix),
                       len(exits),peak,"/".join(reversed(path)) or "-"))
    table(dest/"u35-spr-replay.tsv","edit index price best winners component lower peak path",report)


def run(root,folder,dest):
    checked=set()
    journal,edits=[],[]
    for z in rows(root/"u35-first.tsv"):
        src=raw(z)
        r=Local(src)
        kind=z["test"]
        detail=inspect(folder,z,r,journal)
        check(detail==z["details"],f"census discrepancy {z} versus {detail}")
        if kind in checked:
            continue
        checked.add(kind)
        left=0
        for j in range(r.size+r.width):
            tips=tuple(k for k in range(r.size) if k!=j)
            sites=tuple(k for k in range(r.width) if r.size+k!=j)
            a=local(src,tips,sites)
            result=inspect(folder,z,a,journal)
            left+=int(bool(result))
            edits.append((kind,"tip" if j<r.size else "site",j+1 if j<r.size else j+1-r.size,
                          a.size,a.width,encode(a.start),result or "-"))
        print(kind,z["tips"],"start",z["start"],"details",detail,"surviving deletions",left)
    check(len(checked)==6,"missing test")
    check(all(z[-1]=="-" for z in edits),"surviving deletion")
    temporal(root)
    original_reversal()
    barrier(root,dest)
    table(dest/"u35-replay.tsv","test n width step kind tree price work detail",journal)
    table(dest/"u35-deletions.tsv","test axis index n width start result",edits)


if __name__=="__main__":
    p=ArgumentParser(description=__doc__)
    p.add_argument("--archive",nargs=3,type=Path,metavar=("INPUT","SOLVER_DIR","OUTPUT"))
    a=p.parse_args()
    if a.archive:
        run(*a.archive)
    else:
        with TemporaryDirectory() as work:
            folder=Path(work)
            build(folder)
            subprocess.run([os.environ.get("CXX","g++"),"-std=c++20","-O2","-I",folder,
                            HERE/"u35_native.cpp","-o",folder/"solver"],check=True)
            run(PUBLISHED,folder,folder)
            for name in ("u35-replay.tsv","u35-deletions.tsv","u35-spr-replay.tsv"):
                check((folder/name).read_bytes()==(PUBLISHED/name).read_bytes(),name)
