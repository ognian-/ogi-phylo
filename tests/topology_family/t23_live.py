"""Frozen physical donation experiment. All prediction precedes treatment."""
from argparse import ArgumentParser
from collections import defaultdict
from concurrent.futures import ProcessPoolExecutor
from dataclasses import dataclass
from pathlib import Path

from a15_founder import Experiment,check,parse,proper,table,tags
from a15_founder_native import digest,read
from t18_policy import price
from t19_native import batch
from t19_replan import literal_tree,merged
from t20_live import argmax
from t20_menu import encode
from t21_live import get_donor
from t23_acquire import TOOL,BINARY,CASES
from t23_forecast import forecast,NONE

SEATS=16
METHODS=("base","fixed","bank","full","once","recycle","first","eager","gate",
         "whole","strong","local","trace","trace-gate","trace-pay")
GATES=("gate","whole","strong","local","trace-gate")
UNCAPPED=("bank","full")
TRACE=("trace","trace-gate","trace-pay")
FIXED=("fixed","bank")
RUNS=("case method wave source donor physical fresh release slots signal bought quoted "
      "trace before count0 price count key rules pending profile tbr chart quotes screen done")
TOKENS="case method wave released bought"
SIGNAL=("mode incoming candidates positive gain size work joins scans copies "
        "origin span replacement tree exterior mask")
CONTROL=("case wave released slots start before after launch0 launch1 launchq donor0 donor1 donorq "
         "d0 d1 dq buy quote profile0 profile1 profileq work0 work1 workq")


@dataclass
class State:
    free:frozenset
    held:frozenset=NONE
    tree:object=None
    profile:int=0
    tbr:int=0
    chart:int=0
    quotes:int=0
    screen:int=0
    opportunities:int=0
    done:bool=False


def frames(e,out,case):
    rows=read(out/"lineages.tsv")
    g=CASES.index(case)
    f={}
    for r in rows:
        if int(r["group"])!=g:
            continue
        i,j=int(r["step"]),int(r["donor"])
        check(int(r["seed"])==39101+4*g+j and (i,j)not in f,"wrong lineage")
        t=e.read(parse(r["clades"]))
        check(t.key.hex()==r["key"]and e.score(t)==int(r["score"]),"damaged prefix")
        f[i,j]=t
    check(len(f)==12,"incomplete prefix")
    donors=[f[i,j]for i in range(3)for j in range(4)]
    return merged(donors[-4:-2]),merged(donors),donors


def quotes(e,tool,out,index,bids):
    if not bids:
        return {}
    unique=dict.fromkeys(bids.values())
    result=batch(tool,out/"native","ask-"+str(index),[(e,*k) for k in unique])
    lookup={}
    for b,(r,tree,missing) in zip(unique,result,strict=True):
        check(tree and missing<=b[1] and len(missing)<=b[2],"failed quote")
        t=e.read(frozenset(k for k,_ in tree if k!=e.full))
        check(literal_tree(t)==tree and e.score(t)==int(r["price"]),"invalid physical quote")
        lookup[b]=(t,missing,int(r["work"]))
    return {m:lookup[b]for m,b in bids.items()}


def run_case(args):
    root,folder,name=args
    tool=root/BINARY
    out=folder/name
    out.mkdir(exist_ok=True)
    e=Experiment(root)
    base,bank,prefix=frames(e,folder,name)
    observed=defaultdict(set)
    receipts,tokens,signals,donors,shadow,hindsight=[],[],[],[],[],[]
    states={m:State(bank if m in UNCAPPED else base)for m in METHODS}
    charts,prices,memo,witnesses,trace_log={},{},{},{},[]
    def exact(menu):
        if menu not in prices:
            prices[menu]=price(e,menu)
        return prices[menu][:2]
    def cache(v):
        if v.key not in witnesses:
            witnesses[v.key]=[v.key.hex(),e.score(v),tags(proper(v))]
            observed[e.score(v)].add(proper(v))
        return v.key.hex()
    def advance(source):
        u,p,d=get_donor(e,tool,source,out,memo,donors)
        cache(u)
        return u,p,d
    for i in range(100):
        if all(s.done for s in states.values()):
            break
        basic=states["base"].tree
        info,bids,offers,forecasts={},{},{},{}
        for m,s in states.items():
            if s.done:
                continue
            t=basic if m in FIXED else s.tree
            if i:
                u,prof,tariff=advance(t)
                fresh=literal_tree(u)-s.free
                s.free|=fresh
                released=fresh&s.held
                s.held-=released
                s.profile+=prof
                s.tbr+=tariff
                donor_row=[cache(t),cache(u),e.score(u)]
            else:
                u=None
                fresh=released=NONE
                donor_row=["-","-",0]
            current=s.free|s.held
            room=SEATS-len(s.held)
            can=room and bank-current
            repaid=can and released
            issue=not i and m not in ("base",*UNCAPPED)
            pick=NONE
            prediction=None
            if i and can:
                if m=="eager":
                    issue=bool(fresh)
                elif repaid:
                    if m in ("recycle","trace","trace-pay"):
                        issue=True
                    elif m=="first":
                        issue=not s.opportunities
                    s.opportunities+=1
                modes=[]
                if repaid and m in GATES:
                    modes=["whole" if m=="whole" else "trim"]
                elif m=="eager" and issue:
                    # Evaluation-only negative controls, scored before the
                    # unconditional query and excluded from its meter.
                    modes=["trim","whole"]
                for mode in modes:
                    key=mode,u.key,current,room
                    if key not in forecasts:
                        forecasts[key]=forecast(e,u,prefix,current,room,mode)
                    f=forecasts[key]
                    signals.append([name,m,i,*f.row,encode(f.rights)or"-"])
                    if m in GATES:
                        s.screen+=f.work
                        prediction=f.gain
                        if f.gain>=(2 if m=="strong" else 1):
                            if m=="local":
                                pick=f.rights
                            else:
                                issue=True
            if issue:
                check(can,"unsupported reservation")
                bids[m]=(current,bank-current,room)
            offers[m]=pick
            info[m]=(donor_row,fresh,released,room,prediction,current)
        # All decisions for this wave precede every broad quote in it.
        q=quotes(e,tool,out,i,bids)
        jobs,fast={},{}
        for m,(dr,fresh,released,room,pred,current) in info.items():
            s=states[m]
            if m in q:
                v,buy,work=q[m]
                offers[m]=buy
                s.quotes+=work
                cache(v)
                if i and m in TRACE and (buy or m!="trace-pay"):
                    fast[m]=v
            rights=offers[m]
            check(rights<=bank-current and len(rights)<=room,"foreign purchase")
            s.held|=rights
            menu=current|rights
            check(not s.held&s.free and len(s.held)<=SEATS,"unpaid split")
            if m not in fast:
                jobs[m]=menu
        needed={m:x for m,x in jobs.items()if x not in charts}
        if needed:
            priced=argmax(tool,out,"chart-"+str(i),e,needed)
            for m,r in priced.items():
                charts[jobs[m]]=r
        for m,(dr,fresh,released,room,pred,current) in info.items():
            s=states[m]
            buy=offers[m]
            menu=current|buy
            p0,n0=exact(current)
            if m in fast:
                # The actual decision uses only one native query here.
                # Price/count below are audited without choosing a tie.
                t=fast[m]
                p,n=exact(menu)
                trace_log.append((m,i,t,menu))
            else:
                t,p,n,_,work,_=charts[menu]
                s.chart+=work
            check(literal_tree(t)<=menu and e.score(t)==p<=p0,"bad physical receiver")
            if m in q:
                check(p==e.score(q[m][0]) and bool(buy)==(p<p0),"bad query optimum")
            if i:
                check(p<=e.score(s.tree) and p<=dr[2],"nonmonotone handoff")
                if m=="eager" and m in q:
                    shadow.append((i,len(released),room,dr[2],current,menu,q[m]))
            if m in FIXED:
                s.done=states["base"].done
            else:
                # A tied quote can hand off to another canonical tree on
                # the next unpriced wave even if no split was introduced.
                s.done=bool(i and not fresh and not buy and t.key==s.tree.key)
            s.tree=t
            receipts.append([name,m,i,*dr,len(fresh),len(released),room,
                "-"if pred is None else pred,len(buy),int(m in q),int(m in fast),
                p0,n0,p,n,cache(t),len(menu),len(s.held),s.profile,s.tbr,
                s.chart,s.quotes,s.screen,int(s.done)])
            tokens.append([name,m,i,encode(released)or"-",encode(buy)or"-"])
    check(all(s.done for s in states.values()),"unfinished stream")
    paid=len(donors)
    # No counterfactual launch below can affect a preceding decision.
    extra=dict.fromkeys([x for row in shadow for x in row[4:6]]+[x for *_,x in trace_log])
    missing={i:x for i,x in enumerate(extra)if x not in charts}
    if missing:
        prices2=argmax(tool,out,"audit",e,missing)
        for key,z in prices2.items():
            charts[missing[key]]=z
    discrepancies=[]
    for m,i,t,menu in trace_log:
        v,p,n,*_=charts[menu]
        check((p,n)==exact(menu),"differing audited trace price")
        discrepancies.append([name,m,i,cache(t),cache(v),int(t.key!=v.key)])
    for i,rel,k,before,current,menu,raw in shadow:
        t,p,n,*_=charts[current]
        u,b,c,*_=charts[menu]
        q,rights,work=raw
        actions=[advance(v)for v in (t,u,q)]
        hindsight.append([name,i,rel,k,before,p,b,cache(t),cache(u),cache(q),
            *(cache(x[0])for x in actions),*(e.score(x[0])for x in actions),len(rights),work,
            *(x[1]for x in actions),*(x[2]for x in actions)])
    e.verify(observed)
    for label,fields,rows in (
        ("runs",RUNS,receipts),("events",TOKENS,tokens),
        ("predictions","case method wave "+SIGNAL+" packet",signals),
        ("shadow",CONTROL,
          hindsight),
        ("ties","case method wave trace canonical different",discrepancies),
        ("donors","source price key after profile tbr start_pb witness_pb clades",donors),
        ("witnesses","key price clades",witnesses.values()),
        ("counts","case waves calls additional charts base bank",[[name,max(x[2] for x in receipts),paid,len(donors)-paid,len(charts),len(base),len(bank)]])):
        table(out/(label+".tsv"),fields,rows)
    print("complete",name,paid,len(donors)-paid,len(charts),flush=True)


def seal(root,out,workers):
    check(1<=workers<=2 and digest(root/BINARY)==TOOL,"workers or tool")
    here=Path(__file__).parent
    files=["t23_founders.txt","t23_acquire.py","t23_forecast.py","t23_protocol.txt","t23_live.py"]
    check(digest(here/files[0])==digest(out/"founders.txt"),"cohort changed")
    lock="".join(digest(here/x)+"  "+x+"\n"for x in files)+digest(out/"lineages.tsv")+"  lineages.tsv\n"
    path=out/"seal.sha256"
    check(not path.exists() or path.read_text()==lock,"protocol changed")
    path.write_text(lock)
    with ProcessPoolExecutor(max_workers=workers) as pool:
        list(pool.map(run_case,((root,out,c)for c in CASES)))


if __name__=="__main__":
    cli=ArgumentParser(description=__doc__)
    cli.add_argument("root",type=Path)
    cli.add_argument("out",type=Path)
    cli.add_argument("--workers",type=int,default=2)
    a=cli.parse_args()
    seal(a.root.resolve(),a.out.resolve(),a.workers)
