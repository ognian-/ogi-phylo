"""Exploratory resource allocations using immutable, independent branch prefixes."""
from argparse import ArgumentParser
from collections import defaultdict
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path
from tempfile import TemporaryDirectory
from a15_founder import Experiment,check,proper,table
from a15_founder_native import digest,read
from t19_replan import merged
from t20_live import argmax
from t22_audit import physical
from t22_replay import receipts
from t23_live import State
from t26_acquire import GROUPS,BINARY,TOOL
from t26_live import timeline,prefix,record,RUNS
from t26_branches import DEPTH

CELLS=tuple((r,k-r)for k in range(DEPTH+1)for r in range(k+1))+((DEPTH,DEPTH),)


def name(r,s):
    return f"mix-{r}-{s}"


def allocation(args):
    root,folder,g=args
    e=Experiment(root)
    out=folder/f"mix-{g}"
    out.mkdir(exist_ok=True)
    view=timeline(e,folder,g)[-1]
    _,history=prefix(e,folder,g,"shortcut")
    base=folder/f"branches-{g}"
    payments={(r["method"],int(r["wave"])):r for r in read(base/"runs.tsv")}
    donors={d["source"]:physical(e,d)for d in read(base/"donors.tsv")}
    left=[view["menu"]]
    owned=[view["held"]]
    right=[merged(history[-2:])]
    for i in range(1,DEPTH+1):
        fresh=donors[payments["retry",i]["source"]]
        left.append(left[-1]|fresh)
        owned.append(owned[-1]-fresh)
        right.append(right[-1]|donors[payments["side",i]["source"]])
    items={name(r,s):left[r]|right[s]for r,s in CELLS}
    charts=argmax(root/BINARY,out,"mix-0",e,items)
    observations=defaultdict(set)
    rows=[]
    for r,s in CELLS:
        m=name(r,s)
        a=payments["retry",r]if r else view["row"]
        b=payments["side",s]
        t,p,n,_,fee,_=charts[m]
        check(p<=min(int(a["price"]),int(b["price"])),"lost input")
        held=owned[r]-right[s]
        state=State(items[m]-held,held,t,profile=int(a["profile"])+int(b["profile"]),
                    tbr=int(a["tbr"])+int(b["tbr"]),
                    chart=int(a["chart"])+fee+(int(b["chart"])if s else 0),
                    quotes=int(a["quotes"]),screen=int(a["screen"]))
        rows.append(record(g,m,r+s,state,"-","-",p,n,probe=int(a["probe"])))
        observations[p].add(proper(t))
    e.verify(observations)
    table(out/"runs.tsv",RUNS,rows)
    print("mixed",g,len(rows),e.work["verified"],flush=True)


def run(root,folder,workers):
    check(1<=workers<=2 and digest(root/BINARY)==TOOL,"workers or tool")
    here=Path(__file__).parent
    seal="".join(digest(here/k)+"  "+k+"\n"for k in ("t26_mix.txt","t26_mix.py"))
    seal+="".join(digest(p)+"  "+str(p.relative_to(folder))+"\n"for p in
                  sorted(folder.glob("branches-*/*.tsv")))
    path=folder/"mix.sha256"
    check(not path.exists()or path.read_text()==seal,"changed follow-up")
    path.write_text(seal)
    with ProcessPoolExecutor(max_workers=workers)as pool:
        list(pool.map(allocation,((root,folder,g)for g in range(GROUPS))))


def replay(tool,folder):
    batches=jobs=0
    for g in range(GROUPS):
        with TemporaryDirectory(dir=folder)as tmp:
            n,j=receipts(tool,folder/f"mix-{g}",Path(tmp))
            batches+=n
            jobs+=j
    print("verified mix batches and charts",batches,jobs)


if __name__=="__main__":
    cli=ArgumentParser(description=__doc__)
    cli.add_argument("root",type=Path,help="results root or executable in --native mode")
    cli.add_argument("folder",type=Path)
    cli.add_argument("--workers",type=int,default=2)
    cli.add_argument("--native",action="store_true")
    a=cli.parse_args()
    if a.native:
        replay(a.root.resolve(),a.folder.resolve())
    else:
        run(a.root.resolve(),a.folder.resolve(),a.workers)
