"""Advance both fixed T26 histories after locking external forecast receipts."""
from argparse import ArgumentParser
from collections import defaultdict
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path
from a15_founder import Experiment,check,proper,table
from a15_founder_native import digest
from t19_replan import literal_tree
from t20_live import argmax
from t21_live import get_donor
from t23_live import State
from t25_install import DONORS
from t26_acquire import GROUPS,BINARY,TOOL
from t26_live import MODES,EMPTY,RUNS,EVENTS,seal,record,event,timeline


def from_frame(x):
    r=x["row"]
    return State(x["free"],x["held"],x["tree"],**{k:int(r[k])for k in
                 ("profile","tbr","chart","quotes","screen")})


def donor(e,tool,s,source,out,memo,donors):
    u,p,d=get_donor(e,tool,source,out,memo,donors)
    s.profile+=p
    s.tbr+=d
    fresh=literal_tree(u)-s.free
    released=fresh&s.held
    s.free|=fresh
    s.held-=released
    return u,fresh,released


def main_group(args):
    root,folder,g=args
    out=folder/f"main-{g}"
    out.mkdir(exist_ok=True)
    e=Experiment(root)
    tool=root/BINARY
    states={m:from_frame(timeline(e,folder,g,m,False)[0])for m in MODES}
    memo,donors,events,runs,samples={},[],[],[],defaultdict(set)
    for i in range(2,97):
        active={m:s for m,s in states.items()if not s.done}
        if not active:
            break
        detail={}
        for m,s in active.items():
            detail[m]=donor(e,tool,s,s.tree,out,memo,donors)
            _,fresh,released=detail[m]
            events.append(event(m,i,fresh,released,EMPTY))
        charts=argmax(tool,out,"chart-"+str(i),e,{m:s.free|s.held for m,s in active.items()})
        for m,s in active.items():
            u,fresh,_=detail[m]
            old=s.tree
            s.tree,p,n,_,fee,_=charts[m]
            s.chart+=fee
            check(p<=min(e.score(old),e.score(u)),"lost witness")
            s.done=not fresh and old.key==s.tree.key
            runs.append(record(g,m,i,s,old.key.hex(),u.key.hex(),p,n,e.score(u),stall=s.done))
            for t in (s.tree,u):
                samples[e.score(t)].add(proper(t))
    check(all(s.done for s in states.values()),"wave cap")
    e.verify(samples)
    for name,header,rows in (("runs",RUNS,runs),("events",EVENTS,events),("donors",DONORS,donors)):
        table(out/(name+".tsv"),header,rows)
    print("main",g,len(donors),len(runs),e.work["verified"],flush=True)


def schedule(root,folder,workers,forecast_locks):
    check(1<=workers<=2 and digest(root/BINARY)==TOOL,"workers or tool")
    check((folder/"opening.sha256").read_text()==seal(folder),"opening drift")
    here=Path(__file__).parent
    spec="".join(digest(here/name)+"  "+name+"\n"for name in ("t26_arms.txt","t26_continue.py"))
    spec+=digest(folder/"opening.sha256")+"  opening.sha256\n"
    if forecast_locks:
        check(len(forecast_locks)==2 and len(set(forecast_locks))==2,"two distinct external locks")
        receipt="".join(digest(p)+"  "+str(p.relative_to(folder.parent))+"\n"for p in forecast_locks)
        (folder/"prospective.sha256").write_text(receipt)
    path=folder/"continuation.sha256"
    check(not path.exists()or path.read_text()==spec,"protocol changed")
    path.write_text(spec)
    with ProcessPoolExecutor(max_workers=workers)as pool:
        list(pool.map(main_group,((root,folder,g)for g in range(GROUPS))))


if __name__=="__main__":
    cli=ArgumentParser(description=__doc__)
    cli.add_argument("root",type=Path)
    cli.add_argument("folder",type=Path)
    cli.add_argument("--workers",type=int,default=2)
    cli.add_argument("--locks",nargs=2,type=Path,help="prospective run only, packet and response hashes")
    a=cli.parse_args()
    schedule(a.root.resolve(),a.folder.resolve(),a.workers,[p.resolve()for p in a.locks or ()])
