"""Reprice every T27 action against the actual menus and reconstruct each bill."""
from argparse import ArgumentParser
from collections import defaultdict
from pathlib import Path
from tempfile import TemporaryDirectory
from a15_founder import Experiment,check,table
from a15_founder_native import digest,read
from t26_acquire import GROUPS,BINARY,TOOL
from t26_audit import COST,raw,main,SOURCE,SCREEN
from t26_collect import overlap
from t26_live import timeline,prefix,seal
from t27_acquire import protocol
from t27_audit import checks,DEPTH,CHOICE,CHECK,COEFFICIENTS
from t27_policy import paths
from t27_search import OLD,CONTROL,ROLLOUT,setting

META="panel group policy index method wave tick price count pending rules key "+" ".join(COST)


def prior(root,folder,publish):
    # Reuse the T26 overlap census, then check both T26 d10 cohorts.
    with TemporaryDirectory()as d:
        overlap(root,folder,Path(d))
        lines=(Path(d)/"t26-overlap.tsv").read_text()
        files=(Path(d)/"t26-inputs.sha256").read_text()
    def panel(path):
        rows=[r for g in range(GROUPS) for r in read(path/f"prefix-{g}/native.tsv")]
        return {r["seed"]for r in rows},{r["key"]for r in rows}
    seeds,keys=panel(folder)
    for k in (OLD,OLD.parent/"confirmation"):
        labels,tops=panel(root/k)
        check(not seeds&labels and not keys&tops,"repeated T26 founder")
        lines+=f"{k}\t{len(labels)}\t{len(tops)}\t0\t0\n"
        for g in range(GROUPS):
            p=k/f"prefix-{g}/native.tsv"
            files+=digest(root/p)+"  "+str(p)+"\n"
    for phase in ("prefix","open","main","branches"):
        for p in sorted((root/OLD/f"{phase}-{CONTROL}").glob("*.tsv")):
            files+=digest(p)+"  "+str(p.relative_to(root))+"\n"
    (publish/"t27-overlap.tsv").write_text(lines)
    (publish/"t27-inputs.sha256").write_text(files)


def collect(root,folder,publish):
    check(digest(root/BINARY)==TOOL and (folder/"opening.sha256").read_text()==seal(folder)
          and (folder/"t27-protocol.sha256").read_text()==protocol(),"acquisition drift")
    publish.mkdir(parents=True,exist_ok=True)
    prior(root,folder,publish)
    outputs=defaultdict(list)
    entries=[]
    e=Experiment(root)
    for g in [None,*range(GROUPS)]:
        control=g is None
        g=CONTROL if control else g
        panel="T26"if control else "T27"
        src,out=setting(root,folder,g,control)
        if control:
            active={m:timeline(e,src,g,m,True,True)for m in ("shortcut","native")}
            _,history=prefix(e,src,g,"shortcut")
        else:
            costs,sources=raw(e,root,folder,g)
            active,_,fees,history=main(e,folder,g,costs)
            outputs["sources"]+=sources
            outputs["screens"]+=fees
        probes,offers,log=checks(e,out,g,active["shortcut"][-1],history,panel,outputs)
        outputs["probes"].extend([[panel,*r]for r in log])
        policy=paths(active,probes,offers)
        for label,trace in policy.items():
            for i,r in enumerate(trace):
                entries.append([panel,g,label,i,*(r[k]for k in META.split()[4:])])
        print("verified",panel,g,len(policy),"paths",len(probes)-1,"draws",flush=True)
    norm=read(folder/"normalized.tsv")
    check(len(norm)==2*len(outputs["sources"])==8*GROUPS,"missing physical export controls")
    (publish/"t27-normalized.tsv").write_bytes((folder/"normalized.tsv").read_bytes())
    for name,header in (("sources",SOURCE),("screens",SCREEN),("depth",DEPTH),
                        ("choice",CHOICE),("withdraw",CHECK),("probes","panel "+ROLLOUT),
                        ("coefficients",COEFFICIENTS)):
        rows=outputs[name]
        check(all(len(x)==len(header.split())for x in rows),"wrong fields "+name)
        dest=folder if name=="coefficients"else publish
        table(dest/f"t27-{name}.tsv",header,rows)
    table(folder/"verified.tsv",META,entries)
    print("charged checkpoints",len(entries),flush=True)


if __name__=="__main__":
    cli=ArgumentParser(description=__doc__)
    cli.add_argument("root",type=Path)
    cli.add_argument("folder",type=Path)
    cli.add_argument("publish",type=Path)
    a=cli.parse_args()
    collect(a.root.resolve(),a.folder.resolve(),a.publish.resolve())
