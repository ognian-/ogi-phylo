"""T24 interventions on fresh physical founders with prospective tie locks."""
from argparse import ArgumentParser
from collections import defaultdict
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path

from a15_founder import Experiment,check,parse,proper,table,tags
from a15_founder_native import digest,read
from t19_replan import literal_tree,merged
from t20_live import argmax
from t20_menu import encode
from t21_live import get_donor
from t23_forecast import forecast,NONE
from t23_live import State,SEATS,quotes
from t24_acquire import TOOL,BINARY,CASES
from t24_predict import predict,neutral_four

PACKETS=("now4","late4","late3")
ARMS=("base","bank","full","once","recycle","gate","local",*PACKETS,"uniform","expose")
STAGES={0:"open",3:"third",8:"eighth"}
RUNS=("case method wave source donor physical fresh release slots signal bought quoted "
      "before price count key rules pending profile tbr chart quotes screen done")
POOL=("case stage canonical price count rank key distance gain strict neutral tested "
      "sampled contacts uniform far expose clades")
FORK=("case stage wave method canonical price count source screen quote clades")
TEST=("case stage arm offset source donor physical fresh key price count grammar profile tbr done")
BUNDLE="case wave donor eligible combinations origin graft fee rights"


def frames(e,root,case):
    g=CASES.index(case)
    f={}
    for r in read(root/"lineages.tsv"):
        if int(r["group"])!=g:
            continue
        i,j=int(r["step"]),int(r["donor"])
        u=e.read(parse(r["clades"]))
        check(int(r["seed"])==40101+4*g+j and u.key.hex()==r["key"]and
              e.score(u)==int(r["score"]),"invalid physical prefix")
        f[i,j]=u
    history=[f[i,j]for i in range(3)for j in range(4)]
    return merged(history[-4:-2]),merged(history),history


def trial(args):
    root,folder,name=args
    tool=root/BINARY
    out=folder/name
    out.mkdir(exist_ok=True)
    e=Experiment(root)
    base,bank,prefix=frames(e,folder,name)
    states={m:State(bank if m in ("bank","full")else base)for m in ARMS}
    receipts,tokens,donors,bundles,forecasts,hindsight=[],[],[],[],[],[]
    charts,memo,observed,witness,locks,forks={},{},defaultdict(set),{},[],{}
    def cache(v):
        k=v.key.hex()
        if k not in witness:
            witness[k]=[k,e.score(v),tags(proper(v))]
            observed[e.score(v)].add(proper(v))
        return k
    def advance(v):
        u,p,d=get_donor(e,tool,v,out,memo,donors)
        cache(v)
        cache(u)
        return u,p,d
    def solve(label,requests):
        needs={m:v for m,v in requests.items()if v not in charts}
        if needs:
            fresh=argmax(tool,out,label,e,needs)
            for m,r in fresh.items():
                charts[needs[m]]=r
    def seal(stage,wave,view,t,p,n,room,raw=None):
        choices,pool=predict(e,name,stage,view,t,p,n)
        if raw is None:
            b={"trace":(view,bank-view,room)}
            v,rights,work=quotes(e,tool,out,"fork-"+stage,b)["trace"]
            choices["quote"]=(t if rights else v,work)
        else:
            choices["quote"]=(raw,0)
        rows=[]
        for m,(v,cost)in choices.items():
            check(literal_tree(v)<=view and e.score(v)==p,"changed tie value")
            rows.append([name,stage,wave,m,cache(t),p,n,cache(v),cost if m!="quote"else 0,
                         cost if m=="quote"else 0,tags(proper(v))])
        for kind,header,rows2 in (("draw",POOL,pool),("fork",FORK,rows)):
            path=out/f"{kind}-{stage}.tsv"
            table(path,header,rows2)
            locks.append(digest(path)+"  "+path.name+"\n")
        # No outcome from this decision is available to the predictor.
        (out/"locks.sha256").write_text("".join(locks))
        forks[stage]=view,choices
        return choices
    plan=None
    for i in range(100):
        if all(s.done for s in states.values()):
            break
        common=states["base"].tree
        info,bids,buy,screen={},{},{},{}
        if plan and not plan[1] and i<=3:
            plan=None
        for m,s in states.items():
            if s.done:
                continue
            anchor=common if m=="bank"else s.tree
            if i:
                old=e.score(s.tree)
                u,prof,tariff=advance(anchor)
                fresh=literal_tree(u)-s.free
                s.free|=fresh
                released=fresh&s.held
                s.held-=released
                s.profile+=prof
                s.tbr+=tariff
                donor_row=[cache(anchor),cache(u),e.score(u)]
            else:
                old=0
                fresh=released=NONE
                donor_row=["-","-",0]
            current=s.free|s.held
            room=SEATS-len(s.held)
            issue=not i and m not in ("base","bank","full")
            signal="-"
            rights=NONE
            if i and room and bank-current:
                if released and m=="recycle":
                    issue=True
                if released and m in ("gate","local"):
                    k=u.key,current,room
                    if k not in screen:
                        screen[k]=forecast(e,u,prefix,current,room,"trim")
                    f=screen[k]
                    forecasts.append([name,m,i,*f.row,encode(f.rights)or"-"])
                    s.screen+=f.work
                    signal=f.gain
                    if f.gain>0:
                        if m=="gate":
                            issue=True
                        else:
                            rights=f.rights
                if m in PACKETS:
                    if plan is None and room>=4:
                        r,w,meta=neutral_four(e,u,prefix,current)
                        plan=i,r,w,current,u.key
                        bundles.append([name,i,cache(u),*meta,w,encode(r)or"-"])
                    if plan:
                        start,r,w,view,key=plan
                        if i==start:
                            check(current==view and u.key==key,"different packet menu")
                            s.screen+=w
                        if (m=="now4"and i==start)or(m!="now4"and i==start+1):
                            section=frozenset(sorted(r)[:3])if m=="late3"else r
                            rights=section-current
            if issue:
                bids[m]=(current,bank-current,room)
            info[m]=(donor_row,fresh,released,room,signal,current,old)
            buy[m]=rights
        issued=quotes(e,tool,out,i,bids)
        jobs={}
        for m,(dr,fresh,released,room,signal,current,old)in info.items():
            s=states[m]
            if m in issued:
                v,buy[m],work=issued[m]
                s.quotes+=work
                cache(v)
            rights=buy[m]
            check(rights<=bank-current and len(rights)<=room,"foreign rights")
            s.held|=rights
            jobs[m]=current|rights
        solve("chart-"+str(i),jobs)
        for m,(dr,fresh,released,room,signal,current,old)in info.items():
            s=states[m]
            t,p,n,_,work,_=charts[jobs[m]]
            s.chart+=work
            check(literal_tree(t)<=jobs[m]and e.score(t)==p,"bad minimum")
            if m in issued:
                check(e.score(issued[m][0])==p,"bad purchased minimum")
            if i:
                check(p<=min(old,dr[2]),"lost offered tree")
            s.done=(states["base"].done if m=="bank"else
                    bool(i and not fresh and not buy[m] and t.key==s.tree.key))
            s.tree=t
            if m=="once"and (i in STAGES or s.done):
                if i in STAGES:
                    opening=seal(STAGES[i],i,jobs[m],t,p,n,SEATS-len(s.held),
                                 issued[m][0]if not i else None)
                if s.done:
                    seal("stop",i,jobs[m],t,p,n,SEATS-len(s.held))
            if m in ("expose","uniform")and not i:
                s.tree,fee=opening[m]
                s.screen+=fee
            receipts.append([name,m,i,*dr,len(fresh),len(released),room,signal,
                len(buy[m]),int(m in issued),old,p,n,cache(s.tree),len(jobs[m]),
                len(s.held),s.profile,s.tbr,s.chart,s.quotes,s.screen,int(s.done)])
            tokens.append([name,m,i,encode(released)or"-",encode(buy[m])or"-"])
    check(all(s.done for s in states.values())and "stop"in forks,"no closure")
    primary=len(donors)
    # On observed menus, run the exact next donation from every chosen tie.
    # At the stall also run each other sampled witness, then continue all
    # these forks from the canonical minimum without any further purchase.
    for stage,(view,choices)in forks.items():
        first={m:v for m,(v,_)in choices.items()}
        if stage=="stop":
            for j,r in enumerate(read(out/"draw-stop.tsv")):
                first["draw"+str(j)]=e.read(parse(r["clades"]))
        active={m:(t,view)for m,t in first.items()}
        for idx in range(1,101):
            if not active:
                break
            menu={}
            invoices={}
            for m,(t,current)in active.items():
                u,prof,tariff=advance(t)
                z=literal_tree(u)-current
                menu[m]=current|z
                invoices[m]=cache(t),cache(u),e.score(u),len(z),prof,tariff
            solve(f"check-{stage}-{idx}",menu)
            active={}
            for m,v in menu.items():
                source,donor,price,new,prof,tariff=invoices[m]
                t,p,n,_,work,_=charts[v]
                end=stage!="stop"or(not new and cache(t)==source)
                hindsight.append([name,stage,m,idx,source,donor,price,new,cache(t),p,n,
                                  work,prof,tariff,int(end)])
                if not end:
                    active[m]=t,v
        check(not active,"unstable tie continuation")
    e.verify(observed)
    for label,fields,rows in (
        ("runs",RUNS,receipts),
        ("events","case method wave released bought",tokens),
        ("signals","case method wave mode incoming candidates positive gain size work joins scans "
         "copies origin span replacement tree exterior mask packet",forecasts),
        ("bundles",BUNDLE,bundles),
        ("forks",TEST,hindsight),
        ("donors","source price key after profile tbr start_pb witness_pb clades",donors),
        ("witnesses","key price clades",witness.values()),
        ("counts","case waves calls additional charts base bank",
         [[name,max(x[2]for x in receipts),primary,len(donors)-primary,len(charts),len(base),len(bank)]])):
        table(out/(label+".tsv"),fields,rows)
    print("complete",name,primary,len(donors)-primary,len(charts),flush=True)


def run(root,out,workers):
    here=Path(__file__).parent
    check(digest(root/BINARY)==TOOL and 1<=workers<=2,"wrong binary or worker limit")
    check(digest(out/"founders.txt")==digest(here/"t24_founders.txt"),"wrong prefixes")
    names=("t24_acquire.py","t24_founders.txt","t24_live.py","t24_predict.py","t24_protocol.txt")
    spec="".join(digest(here/name)+"  "+name+"\n"for name in names)
    seal=out/"seal.sha256"
    check(not seal.exists()or seal.read_text()==spec,"protocol changed")
    seal.write_text(spec)
    keys=out/"prefix.sha256"
    data=digest(out/"lineages.tsv")+"  lineages.tsv\n"
    check(not keys.exists()or keys.read_text()==data,"prefix changed")
    keys.write_text(data)
    with ProcessPoolExecutor(max_workers=workers)as pool:
        list(pool.map(trial,((root,out,c)for c in CASES)))


if __name__=="__main__":
    cli=ArgumentParser(description=__doc__)
    cli.add_argument("root",type=Path)
    cli.add_argument("out",type=Path)
    cli.add_argument("--workers",type=int,default=2)
    a=cli.parse_args()
    run(a.root.resolve(),a.out.resolve(),a.workers)
