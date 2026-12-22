"""Acquire fresh, nonoverlapping early prefixes. No continuation labels."""
from argparse import ArgumentParser
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path

from a15_founder import Experiment,check,proper,table,tags
from a15_founder_native import digest,inspect,optimize
from t16_founder_starts import average_linkage
from t21_acquire import donor,literal

TOOL="3b52cdfbfa4010b24332b7c12dcfd56b17521935bb4b039b17fe0b48a50df0c9"
BINARY="larch3-A22-B22.UlN4aieW/integration/larch3"
CASES=tuple(f"early-{i}"for i in range(8))


def trial(args):
    root,tool,out,g=args
    e=Experiment(root)
    e.memo={}
    rows=[]
    for i in range(4*g,4*g+4):
        seed=39101+i
        folder=out/"parents"/str(seed)
        folder.mkdir(parents=True,exist_ok=True)
        first=folder/"initial.pb"
        start=average_linkage(e,seed)
        e.export(start,first)
        direct=folder/"direct"
        report=optimize(e,tool,first,direct)
        stats,_=inspect(e,report,str(seed),direct)
        src=direct/"witness.pb"
        cur=literal(e,src)
        for step in range(3):
            if step:
                path=folder/str(step)
                cur,work,tbr=donor(e,tool,src,path)
                src=path/"witness.pb"
            else:
                work,tbr=stats[-4]+stats[-3],0
            rows.append([seed,g,i%4,step,e.score(start),e.score(cur),work,tbr,
                         cur.key.hex(),digest(src),tags(proper(cur))])
        print("acquired",seed,flush=True)
    return rows


def acquire(root,out,workers):
    tool=root/BINARY
    check(digest(tool)==TOOL and 1<=workers<=2,"wrong binary or concurrency")
    out.mkdir(exist_ok=True,parents=True)
    spec=Path(__file__).with_name("t23_founders.txt")
    check(not (out/"founders.txt").exists() or digest(out/"founders.txt")==digest(spec),
          "changed founder cohort")
    (out/"founders.txt").write_bytes(spec.read_bytes())
    rows=[]
    with ProcessPoolExecutor(max_workers=workers) as pool:
        for batch in pool.map(trial,((root,tool,out,g) for g in range(len(CASES)))):
            rows.extend(batch)
    table(out/"lineages.tsv","seed group donor step entry score work tbr key sha256 clades",rows)


if __name__=="__main__":
    cli=ArgumentParser(description=__doc__)
    cli.add_argument("root",type=Path)
    cli.add_argument("out",type=Path)
    cli.add_argument("--workers",type=int,default=2)
    a=cli.parse_args()
    acquire(a.root.resolve(),a.out.resolve(),a.workers)
