"""One-call counterfactuals for every checkpoint, independent of the live search."""
from argparse import ArgumentParser
from collections import defaultdict
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path
from a15_founder import Experiment,check,parse,proper,table,tags
from a15_founder_native import digest,read
from t18_founder_addresses import Shape,apply
from t18_policy import price
from t19_replan import merged
from t21_live import get_donor
from t25_acquire import GROUPS,BINARY,TOOL
from t25_install import DONORS,MODES,dictionary

RULES=("skip","first","gain","stage","size","two","five")
CLOCK=("seed step mode source opening first second same choice attempts accepted joins scans "
       "screen price best key")
RESULT="seed step mode physical donor profile tbr chart count pairs"


def decisions(e,rank,r):
    t=e.read(parse(r["clades"]))
    i,base=int(r["step"]),int(r["score"])
    check(t.key.hex()==r["key"]and e.score(t)==base,"clock input")
    shape=Shape(e,proper(t))
    items=[]
    for scanned,(_,idx,act)in enumerate(rank,1):
        if not shape.legal(act):
            continue
        prev=e.work["join"]
        u=apply(e,t,act)
        cost=e.work["join"]-prev
        items.append((idx,base-e.score(u),cost,scanned,u,tuple(x.bit_count()for x in act)))
        if len(items)==5:
            break
    check(len(items)==5,"short clock menu")
    first,gain=items[0][:2]
    equal=items[0][-1]==items[1][-1]
    test=i>0 and gain<2
    sizes=dict(skip=0,first=1,gain=1+int(test),two=2,five=5,
               stage=1+int(test or i==1 and first==41),
               size=1+int(test or i==1 and equal))
    best=max(0,max(v[1]for v in items))
    for mode in RULES:
        price_gain=joins=calls=scans=accepted=0
        pick=-1
        selected=t
        for idx,g,w,seen,u,_ in items[:sizes[mode]]:
            calls+=1
            joins+=w
            scans=seen
            if joins>96:
                break
            accepted+=1
            if g>price_gain:
                pick,price_gain,selected=idx,g,u
        if mode=="size" and i==1:
            scans=items[1][3]+6
        screen=(joins+calls)*len(e.columns)+scans*((e.n+63)//64)
        row=[r["seed"],i,mode,r["key"],base,first,items[1][0],int(equal),
             pick,calls,accepted,joins,scans,screen,base-price_gain,best,selected.key.hex()]
        yield row,t,selected


def record(e,rank,folder,g):
    existing={(r["seed"],r["mode"]):r for r in read(folder/"choices.tsv")}
    for r in read(folder/"lineages.tsv"):
        if int(r["group"])!=g:
            continue
        for row,t,u in decisions(e,rank,r):
            if row[1]==1 and row[2]in MODES:
                a=existing[row[0],row[2]]
                check(all(str(x)==a[k]for k,x in zip(CLOCK.split(),row,strict=True)if k in a),
                      "clock and install disagree")
            yield row,t,u


def plan(root,out,verify=False):
    e=Experiment(root)
    rank=dictionary(root)
    rows=[row for g in range(GROUPS)for row,_,_ in record(e,rank,out,g)]
    doc=out/"clock.tsv"
    if verify:
        from t25_audit import same
        same(doc,CLOCK,rows)
    else:
        check(not doc.exists(),"clock already planned")
        table(doc,CLOCK,rows)
    here=Path(__file__).parent
    data="".join(digest(d/k)+"  "+k+"\n"for d,k in
                 ((here,"t25_clock.py"),(here,"t25_clock.txt"),(out,"lineages.tsv"),(out,"clock.tsv")))
    if verify:
        check((out/"clock.sha256").read_text()==data,"clock drift")
    else:
        (out/"clock.sha256").write_text(data)


def trial(args):
    root,folder,g,verify=args
    out=folder/f"clock-{g}"
    if not verify:
        out.mkdir(exist_ok=True)
    e=Experiment(root)
    rank=dictionary(root)
    ledger=folder/f"install-{g}"
    prior={r["source"]:r for r in read(ledger/"donors.tsv")}
    extra={r["source"]:r for r in read(out/"donors.tsv")}if verify else {}
    results=[]
    donors=[]
    memo={}
    samples=defaultdict(set)
    for row,t,u in record(e,rank,folder,g):
        seed,i,m=row[:3]
        if i==1 or verify:
            d=(prior if i==1 else extra)[u.key.hex()]
            v=e.read(parse(d["clades"]))
            check(v.key.hex()==d["key"]and e.score(v)==int(d["after"]) and
                  e.score(u)==int(d["price"]),"unexpected clock donor")
            p,d=d["profile"],d["tbr"]
        else:
            v,p,d=get_donor(e,root/BINARY,u,out,memo,donors)
        a,n,w=price(e,merged([t,u,v]))
        results.append([seed,i,m,e.score(v),v.key.hex(),p,d,a,n,w])
        for x in t,u,v:
            samples[e.score(x)].add(proper(x))
    if verify:
        from t25_audit import same
        same(out/"results.tsv",RESULT,results)
    else:
        e.verify(samples)
        table(out/"donors.tsv",DONORS,donors)
        table(out/"results.tsv",RESULT,results)
        print("clock",g,len(donors),e.work["verified"],flush=True)


def run(root,out,workers):
    check(1<=workers<=2 and digest(root/BINARY)==TOOL,"binary or worker limit")
    plan(root,out)
    with ProcessPoolExecutor(max_workers=workers)as pool:
        list(pool.map(trial,((root,out,g,False)for g in range(GROUPS))))


if __name__=="__main__":
    cli=ArgumentParser(description=__doc__)
    cli.add_argument("root",type=Path)
    cli.add_argument("out",type=Path)
    cli.add_argument("--workers",type=int,default=2)
    a=cli.parse_args()
    run(a.root.resolve(),a.out.resolve(),a.workers)
