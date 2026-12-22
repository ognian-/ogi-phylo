"""Direct replication on the next eight founder groups, after initial pilots.

Keep the same script and treatment rules. Extend only the lineage index
to 8..15. Create a separate registration before acquiring the new starts.
"""
from argparse import ArgumentParser
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path

from a15_founder import check,table
from a15_founder_native import digest
from t23_acquire import BINARY,CASES,TOOL,trial
import t23_live

MORE=tuple(f"early-{i}"for i in range(8,16))
ALL=CASES+MORE
ROOTS=(("initial",CASES),("replication",MORE))


def cohort_path(out,name):
    return out if name=="initial" else out/"replication"


def configure():
    # Keep the original label-to-index map and extend it contiguously.
    t23_live.CASES=ALL


def replicate(args):
    configure()
    return t23_live.run_case(args)


def register(root,out):
    check(digest(root/BINARY)==TOOL,"wrong binary")
    here=Path(__file__).parent
    spec=("T23 direct replication, eight more chronological groups of four\n"
          "Seeds 39133..39164, the original fifteen interventions and work caps.\n"
          "Keep separate summaries, then pool all sixteen groups.\n")
    for f in ("t23_acquire.py","t23_live.py","t23_forecast.py","t23_protocol.txt",
              "t23_founders.txt","t23_replication.py"):
        spec+=digest(here/f)+"  "+f+"\n"
    target=out/"replication.txt"
    check(not target.exists() or target.read_text()==spec,"altered registration")
    target.write_text(spec)


def execute(root,out,workers):
    check(1<=workers<=2,"worker limit")
    register(root,out)
    dest=cohort_path(out,"replication")
    dest.mkdir(exist_ok=True)
    records=[]
    with ProcessPoolExecutor(max_workers=workers) as pool:
        for rows in pool.map(trial,((root,root/BINARY,dest,i)for i in range(8,16))):
            records.extend(rows)
    table(dest/"lineages.tsv","seed group donor step entry score work tbr key sha256 clades",records)
    (dest/"seal.sha256").write_text(digest(dest/"lineages.tsv")+"  lineages.tsv\n"+
                                      digest(out/"replication.txt")+"  ../replication.txt\n")
    with ProcessPoolExecutor(max_workers=workers) as pool:
        list(pool.map(replicate,((root,dest,c)for c in MORE)))


if __name__=="__main__":
    cli=ArgumentParser(description=__doc__)
    cli.add_argument("root",type=Path)
    cli.add_argument("out",type=Path)
    cli.add_argument("--workers",type=int,default=2)
    cli.add_argument("--register",action="store_true")
    a=cli.parse_args()
    if a.register:
        register(a.root.resolve(),a.out.resolve())
    else:
        execute(a.root.resolve(),a.out.resolve(),a.workers)
