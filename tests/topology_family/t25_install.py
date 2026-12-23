"""Install A18-priced moves before, and independently of, the next donor."""
from argparse import ArgumentParser
from collections import Counter,defaultdict
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path
from a15_founder import Experiment,check,parse,proper,table,tags
from a15_founder_native import digest,read
from t18_founder_addresses import Shape,apply,decode
from t18_policy import price
from t19_replan import merged
from t21_live import get_donor
from t25_acquire import START,GROUPS,BINARY,TOOL

A18="larch3-A18-B18.gDtsiCTc/founder"
MODES=("skip","first","stage","two","five")
DECISIONS=("seed group donor mode source opening first choice attempts accepted joins scans "
           "screen price key clades")
DONORS="source price key after profile tbr start_pb witness_pb clades"
OFFERS="seed mode key donor physical profile tbr chart count pairs"
ASKS="seed rank id price gain joins examined key"


def dictionary(root):
    path=root/A18/"dictionary.tsv"
    check(digest(path)=="9286bc185a6298e1d8dcc6fdc05c72505be2a9f68310f6c23b1f8c2d5c15fcb9","A18 drift")
    return sorted((-int(r["gain"]),int(r["id"]),decode(r))for r in read(path))


def select(e,row,rank):
    shape=Shape(e,parse(row["clades"]))
    t=shape.render(e)
    source=e.score(t)
    check(int(row["step"])==1 and t.key.hex()==row["key"] and source==int(row["score"]),
          "unexpected checkpoint")
    seed=int(row["seed"])
    priced=[]
    for seen,(_,i,act)in enumerate(rank,1):
        if not shape.legal(act):
            continue
        before=e.work["join"]
        u=apply(e,t,act)
        cost=e.work["join"]-before
        gain=source-e.score(u)
        priced.append((i,gain,cost,seen,u))
        if len(priced)==5:
            break
    check(len(priced)==5,"incomplete menu")
    offered=[[seed,j,i,source-gain,gain,cost,seen,u.key.hex()]
             for j,(i,gain,cost,seen,u)in enumerate(priced,1)]
    first,initial=priced[0][:2]
    choices=[]
    for mode in MODES:
        size={"skip":0,"first":1,"stage":1+int(initial<2 or first==41),"two":2,"five":5}[mode]
        joins=attempts=accepted=examined=best=0
        pick=-1
        tree=t
        for i,g,cost,seen,u in priced[:size]:
            attempts+=1
            joins+=cost
            examined=seen
            if joins>96:
                break
            accepted+=1
            if g>best:
                pick,best,tree=i,g,u
        # One legality test per visited dictionary record, one reference
        # site row per attempt, even if the last attempt overflowed.
        screen=(joins+attempts)*len(e.columns)+examined*((e.n+63)//64)
        choices.append([seed,row["group"],row["donor"],mode,row["key"],source,first,pick,
                        attempts,accepted,joins,examined,screen,source-best,tree.key.hex(),tags(proper(tree))])
    return choices,offered


def freeze(root,out):
    e=Experiment(root)
    rank=dictionary(root)
    choices=[]
    asks=[]
    history=read(out/"lineages.tsv")
    check([(int(r["seed"]),int(r["step"]))for r in history]==
          [(s,i)for s in range(START,START+4*GROUPS)for i in range(3)],"unexpected cohort")
    for r in history:
        if r["step"]=="1":
            picks,items=select(e,r,rank)
            choices+=picks
            asks+=items
    table(out/"choices.tsv",DECISIONS,choices)
    table(out/"asks.tsv",ASKS,asks)
    here=Path(__file__).parent
    records=[(here,k)for k in ("t25_protocol.txt","t25_install.py","t25_founders.txt","t25_acquire.py")]
    records+=[(out,k)for k in ("founders.txt","lineages.tsv","choices.tsv","asks.tsv")]
    lock="".join(digest(d/k)+"  "+k+"\n"for d,k in records)
    f=out/"install.sha256"
    check(not f.exists() or f.read_text()==lock,"interventions changed")
    f.write_text(lock)


def install(args):
    root,folder,g=args
    out=folder/f"install-{g}"
    out.mkdir(exist_ok=True)
    e=Experiment(root)
    memo={}
    donors=[]
    offered=[]
    samples=defaultdict(set)
    sources={r["seed"]:e.read(parse(r["clades"]))for r in read(folder/"lineages.tsv")
             if int(r["group"])==g and r["step"]=="1"}
    for r in read(folder/"choices.tsv"):
        if int(r["group"])!=g:
            continue
        t=e.read(parse(r["clades"]))
        check(t.key.hex()==r["key"] and e.score(t)==int(r["price"]),"source drift")
        u,p,d=get_donor(e,root/BINARY,t,out,memo,donors)
        # A separate post hoc chart checks the immediate combination. These
        # diagnostics provide no input to the live reserve or its decisions.
        q,n,w=price(e,merged([sources[r["seed"]],t,u]))
        offered.append([r["seed"],r["mode"],r["key"],u.key.hex(),e.score(u),p,d,q,n,w])
        for x in t,u:
            samples[e.score(x)].add(proper(x))
    e.verify(samples)
    table(out/"donors.tsv",DONORS,donors)
    table(out/"offers.tsv",OFFERS,offered)
    print("installed",g,len(donors),len(offered),e.work["verified"],flush=True)


def run(root,out,workers):
    check(1<=workers<=2 and digest(root/BINARY)==TOOL,"binary or worker limit")
    freeze(root,out)
    with ProcessPoolExecutor(max_workers=workers)as pool:
        list(pool.map(install,((root,out,g)for g in range(GROUPS))))


if __name__=="__main__":
    cli=ArgumentParser(description=__doc__)
    cli.add_argument("root",type=Path)
    cli.add_argument("out",type=Path)
    cli.add_argument("--workers",type=int,default=2)
    a=cli.parse_args()
    run(a.root.resolve(),a.out.resolve(),a.workers)
