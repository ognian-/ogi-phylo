"""Audit all T26 events before computing matched summaries."""
from argparse import ArgumentParser
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path
from a15_founder import check,table
from a15_founder_native import digest,read
from t25_small import PRIOR
from t25_install import A18
from t26_acquire import GROUPS,BINARY,TOOL
from t26_audit import audit,IDENTITY,SOURCE,PANEL,TRANSFER,SCREEN
from t26_live import RUNS,seal

OLD=(*PRIOR,"larch3-A25-B25.utnRMJaI/temporal")


def overlap(root,folder,publish):
    records=[r for g in range(GROUPS) for r in read(folder/f"prefix-{g}/native.tsv")]
    current={r["key"]for r in records}
    seeds={r["seed"]for r in records}
    check(len(current)==12*GROUPS and len(seeds)==4*GROUPS,"duplicate input")
    history=[]
    files=[BINARY,A18+"/dictionary.tsv",
           "larch3-A4-B4.VoyOAP9S/run/search/warm/original/search/source.pb"]
    files+=["larch3-A13-B13.Qmik1IPg/run/broad/target-d10/"+name for name in
            ("RESULT.json","disjoint.json","hierarchy.tsv","visits.tsv","trials.tsv","boxes.tsv")]
    for item in OLD:
        path=item+"/lineages.tsv"
        files.append(path)
        old=read(root/path)
        keys={r["key"]for r in old}
        labels={r["seed"]for r in old}
        history.append([item,len(labels),len(keys),len(seeds&labels),len(current&keys)])
        check(not seeds&labels and not current&keys,"panel overlap")
    table(publish/"t26-overlap.tsv","panel seeds keys shared_seeds shared_keys",history)
    (publish/"t26-inputs.sha256").write_text("".join(digest(root/k)+"  "+k+"\n"for k in files))


def collect(root,folder,publish,workers):
    check(1<=workers<=2 and digest(root/BINARY)==TOOL,"workers or tool")
    check((folder/"opening.sha256").read_text()==seal(folder),"changed opening")
    publish.mkdir(exist_ok=True,parents=True)
    overlap(root,folder,publish)
    with ProcessPoolExecutor(max_workers=workers)as pool:
        groups=list(pool.map(audit,((root,folder,g)for g in range(GROUPS))))
    fields=RUNS.split()[:-1]
    trace=[[method,i,*(r[k]for k in fields)]for paths,*_ in groups for method,path in paths.items()
           for i,r in enumerate(path)]
    table(folder/"verified.tsv","policy index "+" ".join(fields),trace)
    for i,(name,header)in enumerate((("sources",SOURCE),("identity",IDENTITY),("footprint",PANEL),
                                    ("transfer",TRANSFER),("screens",SCREEN)),1):
        rows=[r for group in groups for r in group[i]]
        check(all(len(x)==len(header.split())for x in rows),"wrong fields")
        table(publish/f"t26-{name}.tsv",header,rows)
    print("verified",len(trace),"charged policy checkpoints including shared prefixes",flush=True)


if __name__=="__main__":
    cli=ArgumentParser(description=__doc__)
    cli.add_argument("root",type=Path)
    cli.add_argument("out",type=Path)
    cli.add_argument("publish",type=Path)
    cli.add_argument("--workers",type=int,default=2)
    a=cli.parse_args()
    collect(a.root.resolve(),a.out.resolve(),a.publish.resolve(),a.workers)
