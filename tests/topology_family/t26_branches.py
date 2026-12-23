"""Pay for extra tied donors or evolve a cheap complementary history at a stop."""
from argparse import ArgumentParser
from collections import defaultdict
from concurrent.futures import ProcessPoolExecutor
from copy import copy
from hashlib import sha256
from pathlib import Path
from random import Random

from a15_founder import Experiment,check,parse,proper,table,tags
from a15_founder_native import digest
from t19_replan import literal_tree,merged
from t20_live import argmax
from t20_menu import encode
from t23_live import quotes,State
from t24_predict import distribution,neutral_four
from t25_install import DONORS
from t26_acquire import GROUPS,BINARY,TOOL
from t26_live import EMPTY,RUNS,SEATS,record,timeline,prefix
from t26_continue import donor,from_frame

DEPTH=4
DRAW="group order rank key score work clades"
PURCHASE="method room quote screening bought"
ROLL="group method wave gain fresh release foreign"
BRANCHES=("retry","single","immediate","full","defer","limited","neutral")


def draws(e,g,x):
    """Fixed source population. Bill the exact distribution once and each draw used."""
    price,n,build,fee=distribution(e,x["menu"])
    check((price,n)==(x["price"],x["count"]),"different sampling population")
    rng=Random(int.from_bytes(sha256(f"T26/{g}/fixed".encode()).digest()))
    ranks=set()
    chosen=[]
    while len(chosen)<min(DEPTH,n-1):
        j=rng.randrange(n)
        if j in ranks:
            continue
        ranks.add(j)
        u=build(j)
        fee+=e.n*len(e.columns)+(2*e.n-1)*((e.n+63)//64)
        if u.key==x["tree"].key:
            continue
        check(e.score(u)==price and literal_tree(u)<=x["menu"],"ineligible tie")
        chosen.append([g,len(chosen)+1,j,u.key.hex(),price,fee,tags(proper(u))])
    return chosen,fee


def pay_for_side(old,other):
    s=copy(old)
    s.tbr+=other.tbr
    s.profile+=other.profile
    s.chart+=other.chart
    return s


def branch(args):
    root,folder,g=args
    e=Experiment(root)
    tool=root/BINARY
    out=folder/f"branches-{g}"
    out.mkdir(exist_ok=True)
    x=timeline(e,folder,g)[-1]
    check(x["row"]["stall"]=="1","unconfirmed stop")
    base=from_frame(x)
    menu=x["menu"]
    _,history=prefix(e,folder,g,"shortcut")
    pool,probe=draws(e,g,x)
    table(out/"draw.tsv",DRAW,pool)
    (out/"draw.sha256").write_text(digest(out/"draw.tsv")+"  draw.tsv\n")
    memo,donors,runs,roll,purchases,samples={},[],[],[],[],defaultdict(set)
    def keep(t):
        samples[e.score(t)].add(proper(t))
        return t.key.hex()
    def solve(label,s):
        t,p,n,_,cost,_=argmax(tool,out,label,e,{"job":s.free|s.held})["job"]
        s.tree=t
        s.chart+=cost
        keep(t)
        return p,n,cost
    def save(m,i,s,p,n,info=None,probe=0,stalled=False):
        a,b,v=info or ("-","-",0)
        runs.append(record(g,m,i,s,a,b,p,n,v,probe,stalled))
    # A probe source can stop being a current winner. Its rank and price
    # refer to the original stalled population, never to a later chart.
    retry=copy(base)
    if not pool:
        for m in ("retry","single"):
            save(m,0,retry,x["price"],x["count"],probe=probe,stalled=True)
    for _,i,rank,k,p,fee,clades in pool:
        anchor=e.read(parse(clades))
        check(keep(anchor)==k,"draw identity")
        old=e.score(retry.tree)
        u,fresh,released=donor(e,tool,retry,anchor,out,memo,donors)
        q,n,_=solve(f"retry-{i}",retry)
        check(q<=min(old,e.score(u)),"probe rollback")
        info=k,keep(u),e.score(u)
        roll.append([g,"retry",i,old-q,len(fresh),len(released),int(old<p)])
        save("retry",i,retry,q,n,info,fee)
        if i==1:
            save("single",i,retry,q,n,info,fee)
    # Start on the other two last physical donors paid in the common prefix.
    archive=list(history[-2:])
    side=State(merged(archive))
    accumulated=0
    for i in range(DEPTH+1):
        info=None
        if i:
            anchor=side.tree
            u,fresh,_=donor(e,tool,side,anchor,out,memo,donors)
            info=keep(anchor),keep(u),e.score(u)
            archive.append(u)
        p,n,_=solve(f"side-{i}",side)
        archive.append(side.tree)
        stalled=bool(i and not fresh and anchor.key==side.tree.key)
        save("side",i,side,p,n,info,stalled=stalled)
        full=pay_for_side(base,side)
        full.free|=side.free
        full.held-=side.free
        q,k,fee=solve(f"merge-{i}",full)
        check(q<=min(p,x["price"]),"pooled price")
        if not i:
            now=copy(full)
            now.chart-=side.chart
            save("immediate",0,now,q,k)
        if stalled or i==DEPTH:
            save("defer",i,full,q,k)
        full.chart+=accumulated
        accumulated+=fee
        save("full",i,full,q,k,info,stalled=stalled)
        if stalled:
            break

    # Both restricted treatments independently pay the exact price quote.
    room=min(4,SEATS-len(base.held))
    v,bought,cost=quotes(e,tool,out,"final",{"limited":(menu,side.free-menu,room)})["limited"]
    keep(v)
    for m in ("limited","neutral"):
        selected=bought
        screen=0
        if m=="neutral" and not bought and room==4:
            selected,screen,_=neutral_four(e,base.tree,archive,menu)
        check(selected<=side.free-menu and len(selected)<=room,"foreign rights")
        s=pay_for_side(base,side)
        s.held|=selected
        s.quotes+=cost
        s.screen+=screen
        p,n,_=solve(m+"-final",s)
        check(p<=e.score(v) and (screen or p==e.score(v)),"restricted price")
        purchases.append([m,room,cost,screen,encode(selected)or"-"])
        save(m,i,s,p,n)

    e.verify(samples)
    for name,header,rows in (("runs",RUNS,runs),("donors",DONORS,donors),
            ("purchases",PURCHASE,purchases),("probes",ROLL,roll)):
        table(out/(name+".tsv"),header,rows)
    print("branches",g,len(pool),i,len(donors),e.work["verified"],flush=True)


def run(root,folder,workers):
    check(1<=workers<=2 and digest(root/BINARY)==TOOL,"workers or tool")
    here=Path(__file__).parent
    seal="".join(digest(here/name)+"  "+name+"\n"for name in ("t26_arms.txt","t26_branches.py"))
    seal+="".join(digest(p)+"  "+str(p.relative_to(folder))+"\n"for p in
                  sorted(folder.glob("main-*/*.tsv")))
    path=folder/"branches.sha256"
    check(not path.exists()or path.read_text()==seal,"branches changed")
    path.write_text(seal)
    with ProcessPoolExecutor(max_workers=workers)as pool:
        list(pool.map(branch,((root,folder,g)for g in range(GROUPS))))


if __name__=="__main__":
    cli=ArgumentParser(description=__doc__)
    cli.add_argument("root",type=Path)
    cli.add_argument("folder",type=Path)
    cli.add_argument("--workers",type=int,default=2)
    a=cli.parse_args()
    run(a.root.resolve(),a.folder.resolve(),a.workers)
