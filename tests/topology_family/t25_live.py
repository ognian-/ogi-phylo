"""Combine timed physical intervention, bank purchases and paid tied restarts."""
from argparse import ArgumentParser
from collections import defaultdict,deque
from concurrent.futures import ProcessPoolExecutor
from dataclasses import dataclass
from pathlib import Path

from a15_founder import Experiment,check,parse,proper,table,tags
from a15_founder_native import digest,read
from t19_replan import literal_tree,merged
from t20_live import argmax
from t20_menu import encode
from t21_live import get_donor
from t23_forecast import forecast,NONE
from t23_live import State,SEATS,quotes,SIGNAL
from t24_live import POOL
from t24_predict import predict,neutral_four
from t25_acquire import START,GROUPS,BINARY,TOOL
from t25_install import DONORS,MODES


@dataclass(frozen=True)
class Policy:
    mode:str="stage"
    reserve:bool=True
    local:bool=True
    packet:object=1  # None disables, 0 admits immediately, 1 holds one wave.
    probe:str="uniform"


ARMS={
    "base":Policy("skip",False,False,None,"off"),
    "once":Policy("skip",True,False,None,"off"),
    "timed":Policy("stage",True,False,None,"off"),
    "combined":Policy(),
    "no-clock":Policy("skip"),
    "first":Policy("first"),
    "two":Policy("two"),
    "five":Policy("five"),
    "no-local":Policy(local=False),
    "no-packet":Policy(packet=None),
    "now":Policy(packet=0),
    "no-retry":Policy(probe="off"),
    "single":Policy(probe="single"),
    "expose":Policy(probe="expose"),
}
RUNS=("group method wave source donor physical fresh release slots signal local packet "
      "before price count key rules pending profile tbr chart quotes screen probe stall retry done")
EVENTS="group method wave released bought local planned due packet"
BUNDLES="group method wave donor eligible combinations origin graft fee rights"


def frames(e,folder,g):
    """Only direct and first-step inputs plus the assigned physical successors."""
    initial={}
    for r in read(folder/"lineages.tsv"):
        i,j=int(r["step"]),int(r["donor"])
        if int(r["group"])!=g or i>1:
            continue
        t=e.read(parse(r["clades"]))
        check(int(r["seed"])==START+4*g+j and t.key.hex()==r["key"] and
              e.score(t)==int(r["score"]),"bad prefix")
        initial[i,j]=t
    fixed=[initial[i,j]for i in range(2)for j in range(4)]
    inst=folder/f"install-{g}"
    choices={(r["seed"],r["mode"]):r for r in read(folder/"choices.tsv")}
    donors={r["source"]:r for r in read(inst/"donors.tsv")}
    offers={(r["seed"],r["mode"]):r for r in read(inst/"offers.tsv")}
    views={}
    for m in MODES:
        history=fixed.copy()
        p=d=w=0
        for j in range(4):
            k=str(START+4*g+j),m
            a,b=choices[k],offers[k]
            donor=donors[a["key"]]
            t=e.read(parse(donor["clades"]))
            check(fixed[j+4].key.hex()==a["source"] and a["key"]==b["key"] and
                  t.key.hex()==b["donor"]==donor["key"] and e.score(t)==int(b["physical"]),
                  "intervention mismatch")
            history.append(t)
            p+=int(donor["profile"])
            d+=int(donor["tbr"])
            w+=int(a["screen"])
        views[m]=merged(history[-4:-2]),merged(history),history,p,d,w
    return views


def queue(e,policy,choices,pool):
    """Incremental uniform fees, or full feature fee at first exposure probe."""
    items=[dict(zip(POOL.split(),r,strict=True))for r in pool]
    if policy=="expose":
        items.sort(key=lambda r:tuple(-int(r[k])for k in ("gain","strict","neutral","distance")))
    elif policy=="single":
        items=items[:1]
    result=deque()
    fee=0
    for i,r in enumerate(items):
        total=choices["expose"][1] if policy=="expose"else int(r["sampled"])
        u=e.read(parse(r["clades"]))
        check(u.key.hex()==r["key"] and total>=fee,"bad draw")
        result.append((i+1,u,total-fee))
        fee=total
    if items:
        check(result[0][1].key==choices["expose"if policy=="expose"else"uniform"][0].key,"probe order")
    return result


def trial(args):
    root,folder,g=args
    out=folder/f"live-{g}"
    out.mkdir(exist_ok=True)
    tool=root/BINARY
    e=Experiment(root)
    views=frames(e,folder,g)
    states={}
    bids={}
    for m,policy in ARMS.items():
        free,bank,history,p,d,w=views[policy.mode]
        states[m]=State(free,profile=p,tbr=d,screen=w)
        if policy.reserve:
            bids[m]=free,bank-free,SEATS
    opened=quotes(e,tool,out,"open",bids)
    observed=defaultdict(set)
    charts,memo,witness,plans,stopped,probe_fee={},{},{},{},{},defaultdict(int)
    runs,events,bundles,donors,signals,locks=[],[],[],[],[],[]
    def cache(v):
        k=v.key.hex()
        if k not in witness:
            witness[k]=[k,e.score(v),tags(proper(v))]
            observed[e.score(v)].add(proper(v))
        return k
    for wave in range(97):
        if all(s.done for s in states.values()):
            break
        jobs={}
        info={}
        for m,s in states.items():
            if s.done:
                continue
            policy=ARMS[m]
            _,bank,history,*_=views[policy.mode]
            fresh=released=bought=local=packet=planned=NONE
            due=retry=0
            signal="-"
            if wave:
                old=e.score(s.tree)
                anchor=s.tree
                if stopped.get(m):
                    retry,anchor,fee=stopped[m].popleft()
                    probe_fee[m]+=fee
                    check(e.score(anchor)==old and literal_tree(anchor)<=s.free|s.held,"stale probe")
                u,prof,tariff=get_donor(e,tool,anchor,out,memo,donors)
                s.profile+=prof
                s.tbr+=tariff
                donor_row=[cache(anchor),cache(u),e.score(u)]
                fresh=literal_tree(u)-s.free
                s.free|=fresh
                released=fresh&s.held
                s.held-=released
            else:
                old=0
                donor_row=["-","-",0]
            current=s.free|s.held
            room=SEATS-len(s.held)
            if not wave and m in opened:
                v,bought,s.quotes=opened[m]
                cache(v)
            elif wave and m not in stopped:
                if policy.local and released and room and bank-current:
                    f=forecast(e,u,history,current,room,"trim")
                    signals.append([g,m,wave,*f.row,encode(f.rights)or"-"])
                    s.screen+=f.work
                    signal=f.gain
                    if f.gain>0:
                        local=f.rights
                view=current|local
                vacant=room-len(local)
                if policy.packet is not None and m not in plans and wave<=3 and vacant>=4 and bank-view:
                    planned,fee,meta=neutral_four(e,u,history,view)
                    s.screen+=fee
                    bundles.append([g,m,wave,cache(u),*meta,fee,encode(planned)or"-"])
                    if planned:
                        plans[m]=wave+policy.packet,planned
                if m in plans and plans[m][0]==wave:
                    remain=plans[m][1]-view
                    due=len(remain)
                    if due<=vacant:
                        packet=remain
                bought=local|packet
            check(bought<=bank-current and len(bought)<=room and not s.held&s.free,"rights")
            s.held|=bought
            jobs[m]=current|bought
            info[m]=(donor_row,fresh,released,room,signal,local,packet,old,retry)
            events.append([g,m,wave,*(encode(x)or"-"for x in (released,bought,local,planned)),
                           due,encode(packet)or"-"])
        needs={m:v for m,v in jobs.items()if v not in charts}
        if needs:
            for m,r in argmax(tool,out,"chart-"+str(wave),e,needs).items():
                charts[needs[m]]=r
        for m,menu in jobs.items():
            s=states[m]
            dr,fresh,released,room,signal,local,packet,old,retry=info[m]
            t,p,n,_,work,_=charts[menu]
            s.chart+=work
            check(literal_tree(t)<=menu and e.score(t)==p,"bad minimum")
            if wave:
                check(p<=min(old,dr[2]),"lost offered tree")
            elif m in opened:
                check(e.score(opened[m][0])==p,"reservation price")
            if retry and p<old:
                stopped[m].clear()
            waiting=m in plans and plans[m][0]>wave
            flat=bool(wave and not (fresh or local or packet or waiting or retry)and t.key==s.tree.key)
            stall=flat and m not in stopped
            if stall:
                stopped[m]=deque()
                policy=ARMS[m].probe
                if policy!="off":
                    choices,pool=predict(e,f"live-{g}","stop",menu,t,p,n)
                    path=out/f"draw-{m}.tsv"
                    table(path,POOL,pool)
                    locks.append(digest(path)+"  "+path.name+"\n")
                    (out/"locks.sha256").write_text("".join(locks))
                    stopped[m]=queue(e,policy,choices,pool)
                    if not stopped[m]:
                        probe_fee[m]+=choices["uniform"][1]
            s.done=flat and not stopped[m]
            s.tree=t
            runs.append([g,m,wave,*dr,len(fresh),len(released),room,signal,len(local),
                         len(packet),old,p,n,cache(t),len(menu),len(s.held),s.profile,s.tbr,
                         s.chart,s.quotes,s.screen,probe_fee[m],int(stall),retry,int(s.done)])
    check(all(s.done for s in states.values())and len(stopped)==len(ARMS),"unclosed policy")
    e.verify(observed)
    for label,fields,rows in (
        ("runs",RUNS,runs),("events",EVENTS,events),("bundles",BUNDLES,bundles),
        ("signals","group method wave "+SIGNAL+" packet",signals),
        ("donors",DONORS,donors),("witnesses","key price clades",witness.values())):
        table(out/(label+".tsv"),fields,rows)
    print("live",g,len(donors),len(charts),len(runs),len(witness),flush=True)


def seal(folder):
    here=Path(__file__).parent
    src=["t25_live.py","t23_live.py","t23_forecast.py","t24_predict.py"]
    files=["install.sha256","lineages.tsv","choices.tsv"]+[f"install-{g}/{k}.tsv"
           for g in range(GROUPS) for k in ("offers","donors")]
    return "".join(digest(base/name)+"  "+name+"\n"for base,names in
                   ((here,src),(folder,files))for name in names)


def run(root,out,workers):
    check(1<=workers<=2 and digest(root/BINARY)==TOOL,"binary or worker limit")
    f=out/"live.sha256"
    data=seal(out)
    check(not f.exists()or f.read_text()==data,"live inputs drifted")
    f.write_text(data)
    with ProcessPoolExecutor(max_workers=workers)as pool:
        list(pool.map(trial,((root,out,g)for g in range(GROUPS))))


if __name__=="__main__":
    cli=ArgumentParser(description=__doc__)
    cli.add_argument("root",type=Path)
    cli.add_argument("out",type=Path)
    cli.add_argument("--workers",type=int,default=2)
    a=cli.parse_args()
    run(a.root.resolve(),a.out.resolve(),a.workers)
