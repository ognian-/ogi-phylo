"""T26 first donor and four-right offers. No later outcomes available at this stage."""
from argparse import ArgumentParser
from collections import defaultdict
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path
from a15_founder import Experiment,check,parse,proper,table,tags
from a15_founder_native import digest,read
from t19_replan import literal_tree,merged
from t20_live import argmax
from t20_menu import encode
from t21_menu import uncode
from t21_live import get_donor
from t23_live import quotes,State
from t24_predict import neutral_four
from t25_install import DONORS
from t26_acquire import START,GROUPS,BINARY,TOOL
from t26_packets import offers

MODES=("shortcut","native")
EMPTY=frozenset()
INITIAL=12
SEATS=16
RUNS=("group method wave source donor physical key price count rules pending "
      "profile tbr chart quotes screen probe stall clades")
EVENTS="method wave fresh released bought"
OPTIONS="method rank origin key work rights"
SCREENS="method selected charged full"


def prefix(e,folder,g,mode):
    base=folder/f"prefix-{g}"
    native={(int(r["step"]),int(r["donor"])):r for r in read(base/"native.tsv")}
    acts={int(r["seed"]):r for r in read(base/"actions.tsv")}
    donors={r["source"]:r for r in read(base/"donors.tsv")}
    history=[]
    s=State(EMPTY)
    for i in range(3):
        for j in range(4):
            seed=START+4*g+j
            n=native[i,j]
            a=acts[seed]
            check(int(n["seed"])==seed and int(n["group"])==g,"prefix mismatch")
            if mode=="native" or not i:
                r=n
                if i:
                    s.tbr+=int(n["tbr"])
                    s.profile+=int(n["work"])
            elif i==1:
                r=a
                s.screen+=int(a["fee"])
            else:
                r=donors[a["key"]]
                s.profile+=int(r["profile"])
                s.tbr+=int(r["tbr"])
            t=e.read(parse(r["clades"]))
            check(t.key.hex()==r["key"] and e.score(t)==int(r.get("score",r.get("after"))),"bad prefix")
            history.append(t)
    s.free=merged(history[-4:-2])
    return s,history


def record(g,mode,wave,s,source,donor,price,count,physical=0,probe=0,stall=False):
    return [g,mode,wave,source,donor,physical,s.tree.key.hex(),price,count,
            len(s.free|s.held),len(s.held),s.profile,s.tbr,s.chart,s.quotes,s.screen,
            probe,int(stall),tags(proper(s.tree))]


def event(mode,wave,fresh,released,bought):
    return [mode,wave,*(encode(x)or"-"for x in (fresh,released,bought))]


def opening(args):
    root,folder,g=args
    out=folder/f"open-{g}"
    out.mkdir(exist_ok=True)
    e=Experiment(root)
    tool=root/BINARY
    states={m:prefix(e,folder,g,m)for m in MODES}
    bids={m:(s.free,merged(h)-s.free,INITIAL)for m,(s,h)in states.items()}
    reservations=quotes(e,tool,out,"open",bids)
    menus={m:s.free|reservations[m][1]for m,(s,h)in states.items()}
    charts=argmax(tool,out,"chart-0",e,menus)
    runs,events,options,screens,donors=[],[],[],[],[]
    sampled=defaultdict(set)
    memo={}
    for m,(s,history)in states.items():
        v,s.held,s.quotes=reservations[m]
        s.tree,p,n,_,s.chart,_=charts[m]
        check(e.score(v)==p and len(s.held)<=INITIAL,"bad reservation")
        runs.append(record(g,m,0,s,"-","-",p,n))
        events.append(event(m,0,EMPTY,EMPTY,s.held))
        u,prof,tariff=get_donor(e,tool,s.tree,out,memo,donors)
        for t in (s.tree,u,v):
            sampled[e.score(t)].add(proper(t))
        s.profile+=prof
        s.tbr+=tariff
        fresh=literal_tree(u)-s.free
        s.free|=fresh
        released=s.held&fresh
        s.held-=released
        current=s.free|s.held
        proposals,full=offers(e,u,history,current)
        selected,cost,_=neutral_four(e,u,history,current)
        check((proposals[0][0],proposals[0][3])==(selected,cost) if proposals else
              not selected and cost==full,"T24 mismatch")
        for idx,(extra,where,key,bill)in enumerate(proposals):
            check(len(extra)==4 and extra<=merged(history)-current,"bad packet")
            options.append([m,idx,where,key,bill,encode(extra)])
        s.screen+=cost
        screens.append([m,len(selected),cost,full])
        s.held|=selected
        check(len(s.held)<=SEATS,"seat limit")
        events.append(event(m,1,fresh,released,selected))
    menus={m:s.free|s.held for m,(s,_)in states.items()}
    advanced=argmax(tool,out,"chart-1",e,menus)
    for m,(s,_)in states.items():
        source=s.tree.key.hex()
        u=memo[s.tree.key][0]
        s.tree,p,n,_,fee,_=advanced[m]
        s.chart+=fee
        check(p<=min(charts[m][1],e.score(u)),"lost donor")
        sampled[p].add(proper(s.tree))
        runs.append(record(g,m,1,s,source,u.key.hex(),p,n,e.score(u)))
    e.verify(sampled)
    for name,header,rows in (("runs",RUNS,runs),("events",EVENTS,events),
            ("donors",DONORS,donors),("candidates",OPTIONS,options),("screens",SCREENS,screens)):
        table(out/(name+".tsv"),header,rows)
    print("open",g,*(sum(r[0]==m for r in options)for m in MODES),flush=True)


def packets(e,folder,g,mode="shortcut"):
    return [uncode(r["rights"])for r in read(folder/f"open-{g}/candidates.tsv")if r["method"]==mode]


def receipts(folder,g,mode,include_future):
    for phase in ("open","main")if include_future else ("open",):
        path=folder/f"{phase}-{g}"
        grants={int(r["wave"]):r for r in read(path/"events.tsv")if r["method"]==mode}
        donors={r["source"]:r for r in read(path/"donors.tsv")}
        for r in read(path/"runs.tsv"):
            if r["method"]!=mode:
                continue
            yield r,grants[int(r["wave"])],donors.get(r["source"])


def timeline(e,folder,g,mode="shortcut",include_future=True,include_opening=False):
    """Inclusive of wave one through the confirmed stall. Empty opening donor."""
    s,_=prefix(e,folder,g,mode)
    out=[]
    for r,ev,d in receipts(folder,g,mode,include_future):
        i=int(r["wave"])
        donor=e.read(parse(d["clades"]))if i else None
        fresh,released,buy=(uncode(ev[k])for k in ("fresh","released","bought"))
        if i:
            check(s.tree.key.hex()==r["source"] and donor.key.hex()==r["donor"] and
                  fresh==literal_tree(donor)-s.free and released==fresh&s.held,"wrong grants")
        s.free|=fresh
        s.held=(s.held-released)|buy
        s.tree=e.read(parse(r["clades"]))
        check(s.tree.key.hex()==r["key"] and len(s.held)==int(r["pending"]) and
              len(s.free|s.held)==int(r["rules"]),"timeline drift")
        if i or include_opening:
            out.append(dict(wave=i,menu=s.free|s.held,tree=s.tree,donor=donor,held=s.held,
                            price=int(r["price"]),count=int(r["count"]),free=s.free,
                            bought=buy,released=released,row=r))
    return out


def load(e,folder,g,mode="shortcut"):
    _,history=prefix(e,folder,g,mode)
    r,=timeline(e,folder,g,mode,False)
    return history,r["menu"],r["tree"],r["donor"],r["held"],r["bought"]


def seal(folder):
    here=Path(__file__).parent
    data=[(here,name)for name in ("t26_protocol.txt","t26_acquire.py","t26_live.py","t26_packets.py")]
    data+=[(folder,p.relative_to(folder))for p in sorted(folder.glob("*-*/*.tsv"))
           if p.parent.name.startswith(("prefix-","open-"))]
    return "".join(digest(d/k)+"  "+str(k)+"\n"for d,k in data)


def run(root,folder,workers):
    check(1<=workers<=2 and digest(root/BINARY)==TOOL,"workers or tool")
    with ProcessPoolExecutor(max_workers=workers)as pool:
        list(pool.map(opening,((root,folder,g)for g in range(GROUPS))))
    spec=seal(folder)
    path=folder/"opening.sha256"
    check(not path.exists()or path.read_text()==spec,"opening drift")
    path.write_text(spec)


if __name__=="__main__":
    cli=ArgumentParser(description=__doc__)
    cli.add_argument("root",type=Path)
    cli.add_argument("folder",type=Path)
    cli.add_argument("--workers",type=int,default=2)
    a=cli.parse_args()
    run(a.root.resolve(),a.folder.resolve(),a.workers)
