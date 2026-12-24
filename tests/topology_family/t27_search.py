"""Fresh probes and dormant-bank quotes at three fixed retry depths."""
from argparse import ArgumentParser
from collections import defaultdict
from pathlib import Path
from a15_founder import Experiment,check,parse,proper,table
from a15_founder_native import digest,read
from t19_replan import merged
from t20_live import argmax
from t20_menu import encode
from t23_live import quotes
from t25_install import DONORS
from t26_acquire import GROUPS,BINARY,TOOL
from t26_branches import draws,DRAW
from t26_continue import donor,from_frame
import t26_live as live
from t27_acquire import START

OLD=Path("larch3-A26-B26.aSa3Lwr5/temporal")
CONTROL=3
OPTIONS=("four","five","variable")
CHECKPOINTS=(0,2,4)
FIELDS="probes offer cap price used quote_work chart_work final_count rights"
ROLLOUT="group order score donor_score gain added released foreign"


def setting(root,folder,g,prior):
    live.START=46101 if prior else START
    src=root/OLD if prior else folder
    out=folder/("regression"if prior else f"branches-{g}")
    return src,out


def caps(held):
    room=live.SEATS-len(held)
    return dict(four=min(4,room),five=min(5,room),variable=room)


def acquire(root,folder,g,prior):
    e=Experiment(root)
    tool=root/BINARY
    src,out=setting(root,folder,g,prior)
    out.mkdir()
    x=live.timeline(e,src,g)[-1]
    check(x["row"]["stall"]=="1","missing canonical stop")
    _,history=live.prefix(e,src,g,"shortcut")
    side=merged(history[-2:])
    pool,_=draws(e,g,x)
    table(out/"draw.tsv",DRAW,pool)
    (out/"draw.sha256").write_text(digest(out/"draw.tsv")+"  draw.tsv\n")
    memo,donors,runs,roll,purchases,samples={},[],[],[],[],defaultdict(set)
    def keep(t):
        samples[e.score(t)].add(proper(t))
        return t.key.hex()
    s=from_frame(x)
    views=[(x["menu"],s.held)]
    for _,i,rank,k,p,fee,clades in pool:
        anchor=e.read(parse(clades))
        check(keep(anchor)==k,"draw mismatch")
        old=e.score(s.tree)
        u,fresh,released=donor(e,tool,s,anchor,out,memo,donors)
        menu=s.free|s.held
        views.append((menu,s.held))
        s.tree,q,n,_,work,_=argmax(tool,out,f"retry-{i}",e,{"job":menu})["job"]
        s.chart+=work
        keep(s.tree)
        check(q<=min(old,e.score(u)),"lost probe")
        roll.append([g,i,old,e.score(u),old-q,len(fresh),len(released),int(old<p)])
        runs.append(live.record(g,"retry",i,s,k,keep(u),q,n,e.score(u),fee))
    # Disjoint requests can share native invocations. Each policy pays a
    # stand-alone bill, including all its failed quotes and accepted charts.
    for depth in CHECKPOINTS:
        menu,held=views[min(depth,len(pool))]
        extra=side-menu
        bids={k:(menu,extra,w)for k,w in caps(held).items()}
        offers=quotes(e,tool,out,depth,bids)
        selections={m:ans[1]for m,ans in offers.items()}
        selections["full"]=extra
        charts=argmax(tool,out,f"admit-{depth}",e,{m:menu|s for m,s in selections.items()})
        for m,chosen in selections.items():
            t,p,n,_,fee,_=charts[m]
            keep(t)
            c=len(extra)
            work=0
            if m!="full":
                u,used,work=offers[m]
                keep(u)
                c=bids[m][2]
                check(e.score(u)==p and len(used)<=c and chosen<=extra,"quote drift")
            purchases.append([depth,m,c,p,len(chosen),work,fee,n,encode(chosen)or"-"])
    e.verify(samples)
    for name,header,rows in (("runs",live.RUNS,runs),("donors",DONORS,donors),
            ("purchases",FIELDS,purchases),("probes",ROLLOUT,roll)):
        table(out/(name+".tsv"),header,rows)
    if prior:
        old=[r for r in read(src/f"branches-{g}/runs.tsv")if r["method"]=="retry"]
        check(old==read(out/"runs.tsv"),"T26 replay diverged")
    print(out.name,"probes",len(pool),"Sankoff",e.work["verified"],flush=True)


def run(root,folder,mode):
    check(digest(root/BINARY)==TOOL,"wrong binary")
    if mode!="fresh":
        acquire(root,folder,CONTROL,True)
    if mode!="regression":
        for g in range(GROUPS):
            acquire(root,folder,g,False)


if __name__=="__main__":
    cli=ArgumentParser(description=__doc__)
    cli.add_argument("root",type=Path)
    cli.add_argument("folder",type=Path)
    cli.add_argument("--mode",choices=("fresh","regression","both"),default="both")
    a=cli.parse_args()
    run(a.root.resolve(),a.folder.resolve(),a.mode)
