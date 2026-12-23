"""T24 donor prefixes from 40 new UPGMA tie seeds."""
from argparse import ArgumentParser
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path

from a15_founder import check,table
from a15_founder_native import digest
from t23_acquire import TOOL,trial

BINARY="larch3-A23-B23.7YViPMG3/integration/larch3"
CASES=tuple(f"fresh-{i}"for i in range(10))
OFFSET=(40101-39101)//4


def acquire(root,out,workers):
    check(1<=workers<=2 and digest(root/BINARY)==TOOL,"binary or worker limit")
    spec=Path(__file__).with_name("t24_founders.txt")
    out.mkdir(exist_ok=True,parents=True)
    seal=out/"founders.txt"
    check(not seal.exists() or digest(seal)==digest(spec),"cohort drift")
    seal.write_bytes(spec.read_bytes())
    records=[]
    with ProcessPoolExecutor(max_workers=workers) as pool:
        for rows in pool.map(trial,((root,root/BINARY,out,g+OFFSET)for g in range(len(CASES)))):
            for r in rows:
                r[1]-=OFFSET
                check(r[0]==40101+4*r[1]+r[2],"wrong lineage map")
                records.append(r)
    check(len(records)==12*len(CASES),"missing founders")
    table(out/"lineages.tsv","seed group donor step entry score work tbr key sha256 clades",records)


if __name__=="__main__":
    cli=ArgumentParser(description=__doc__)
    cli.add_argument("root",type=Path)
    cli.add_argument("out",type=Path)
    cli.add_argument("--workers",type=int,default=2)
    a=cli.parse_args()
    acquire(a.root.resolve(),a.out.resolve(),a.workers)
