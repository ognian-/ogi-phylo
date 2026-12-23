"""Fresh T26 d10 founders and the preregistered first historical substitution."""
from argparse import ArgumentParser
from concurrent.futures import ProcessPoolExecutor
from collections import defaultdict
from pathlib import Path
from a15_founder import Experiment,check,parse,proper,table,tags
from a15_founder_native import digest,read
from t18_founder_addresses import Shape,apply
from t21_live import get_donor
from t23_acquire import trial,TOOL
from t25_acquire import BINARY
from t25_install import DONORS,dictionary

START=46101
GROUPS=10
HISTORY="seed group donor step entry score work tbr key sha256 clades"
ACTIONS="seed id scanned joins fee gain chosen key score clades"


def intervention(e,r,ranking):
    shape=Shape(e,parse(r["clades"]))
    t=shape.render(e)
    check(int(r["step"])==0 and t.key.hex()==r["key"]and e.score(t)==int(r["score"]),"direct")
    for seen,(_,idx,act)in enumerate(ranking,1):
        if shape.legal(act):
            before=e.work["join"]
            u=apply(e,t,act)
            joins=e.work["join"]-before
            gain=e.score(t)-e.score(u)
            fee=(joins+1)*len(e.columns)+seen*((e.n+63)//64)
            keep=gain>0 and joins<=96
            v=u if keep else t
            return v,[r["seed"],idx,seen,joins,fee,gain,int(keep),v.key.hex(),e.score(v),tags(proper(v))]
    raise AssertionError("no legal historical operation")


def group(args):
    root,folder,g=args
    base=folder/f"prefix-{g}"
    base.mkdir(exist_ok=True)
    records=trial((root,root/BINARY,base,(START-39101)//4+g))
    for r in records:
        r[1]=g
        check(r[0]==START+4*g+r[2],"wrong group")
    table(base/"native.tsv",HISTORY,records)
    e=Experiment(root)
    rank=dictionary(root)
    rows=read(base/"native.tsv")
    proposals=[intervention(e,r,rank)for r in rows if r["step"]=="0"]
    table(base/"actions.tsv",ACTIONS,[row for t,row in proposals])
    (base/"actions.sha256").write_text(digest(base/"actions.tsv")+"  actions.tsv\n")
    memo,donors,samples={},[],defaultdict(set)
    for t,_ in proposals:
        u,_,_=get_donor(e,root/BINARY,t,base,memo,donors)
        for v in (t,u):
            samples[e.score(v)].add(proper(v))
    e.verify(samples)
    table(base/"donors.tsv",DONORS,donors)
    print("prefix",g,len(donors),flush=True)


def acquire(root,out,workers):
    check(1<=workers<=2 and digest(root/BINARY)==TOOL,"workers or tool")
    out.mkdir(exist_ok=True,parents=True)
    here=Path(__file__).parent
    seal="".join(digest(here/k)+"  "+k+"\n"for k in ("t26_protocol.txt","t26_acquire.py"))
    path=out/"protocol.sha256"
    check(not path.exists()or path.read_text()==seal,"changed protocol")
    path.write_text(seal)
    with ProcessPoolExecutor(max_workers=workers)as pool:
        list(pool.map(group,((root,out,g)for g in range(GROUPS))))


if __name__=="__main__":
    cli=ArgumentParser(description=__doc__)
    cli.add_argument("root",type=Path)
    cli.add_argument("out",type=Path)
    cli.add_argument("--workers",type=int,default=2)
    a=cli.parse_args()
    acquire(a.root.resolve(),a.out.resolve(),a.workers)
