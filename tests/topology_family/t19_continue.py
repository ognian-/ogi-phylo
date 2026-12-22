"""Resume the new grammar witnesses under native TBR. Re-test motif composition."""
from argparse import ArgumentParser
from collections import defaultdict
from itertools import islice
from pathlib import Path

from a15_founder import Experiment, check, parse, proper, table
from a15_founder_native import digest, read, tbr
from t16_founder_starts import DONOR
from t18_founder_addresses import decode, trajectories
from t18_founder_escape import closure


def motifs(root):
    path = Path(__file__).resolve().parents[2]/"publication/A18-B18/t18-founder-motifs.tsv"
    check(digest(path) == "b47db1c4e5dc9fd4b098497333d98942ac0866357a8030a1cbbabf598b96b925","motif drift")
    ranked = [(decode(r),tuple(int(r[k+"2"], 16) for k in ("m","d","x"))) for r in read(path)]
    return ranked, list(dict.fromkeys(a for motif in ranked for a in motif))


def compound(root,out,publish):
    e=Experiment(root)
    ranked,letters=motifs(root)
    records,labels,verify = [],[],defaultdict(set)
    baseline = {r["lineage"]:r for r in read(publish/"t19-pairs.tsv")}
    for name,seq in trajectories(out).items():
        term = seq[-1]
        anchor = e.read(parse(term["clades"]))
        check(anchor.key.hex()==term["key"],"native terminal")
        result,costs = closure(e,name,anchor,letters,ranked,labels)
        first = baseline[name]
        score = e.score(result)
        check(score<=int(first["best"]), "pair omitted")
        verify[score].add(proper(result))
        pb = out/f"compound-{name}.pb"
        e.export(result,pb)
        records.append([name,term["score"],first["best"],score,*costs,digest(pb)])
    e.verify(verify)
    table(publish/"t19-compound.tsv","lineage start pair final word trees tests probes joins sha256",records)
    table(out/"compound-labels.tsv","lineage first second named source prefix final",labels)


def finish(root,out,publish,panel):
    e=Experiment(root)
    e.memo={}
    exe = root/"atg-reversals.kWiz1OWq/release/final/bin/larch3"
    check(digest(exe)==DONOR,"native donor changed")
    folder=out/panel/"finish"
    folder.mkdir(exist_ok=True)
    records,log,seen = [],[],{}
    for r in read(out/panel/"endpoints.tsv"):
        key=r["key"]
        if key not in seen:
            node=e.read(parse(r["clades"]))
            check(e.score(node)==int(r["score"]) and node.key.hex()==key,"changed survivor")
            root_name=f"{r['group']}-{r['mode']}"
            start=folder/f"{root_name}.pb"
            e.export(node,start)
            batch,steps=0,[]
            while True:
                where=folder/root_name/str(batch)
                for record in islice(tbr(e,exe,start,where,root_name),24):
                    start=where/f"{record[1]}.pb"
                    log.append([root_name,len(steps),record[4],record[5],record[10],
                                record[2],record[3],start.relative_to(out)])
                    steps.append(record)
                if steps[-1][4]==steps[-1][5]:
                    break
                batch+=1
            check(steps[0][4]==int(r["score"]),"starting price")
            seen[key]=[root_name,len(steps),sum(r[10] for r in steps),steps[-1][5],steps[-1][3]]
        records.append([panel,r["group"],r["mode"],r["score"],*seen[key]])
    table(out/panel/"resume-paths.tsv","root step price best work source target path",log)
    table(publish/f"t19-{panel}-finish.tsv","panel group mode start replay scans work final sha256",records)
    print("verified native continuation",panel,len(seen),len(log),flush=True)


if __name__=="__main__":
    cli=ArgumentParser(description=__doc__)
    for x in ("source","out","publish"):
        cli.add_argument(x,type=Path)
    cli.add_argument("panels",nargs="*",default=("compound","step8","step20","d10"))
    args=cli.parse_args()
    for panel in args.panels:
        if panel=="compound":
            compound(args.source,args.out,args.publish)
        else:
            finish(args.source,args.out,args.publish,panel)
