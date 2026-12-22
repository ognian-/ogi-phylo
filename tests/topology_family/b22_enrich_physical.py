"""Reconstruct selected physical omissions and their locked alternative routes."""
from pathlib import Path
import csv
import sys
from a15_founder import Experiment, nodes, parse
from b18_rectangles import table


def run(x,root):
    e=Experiment(root)
    rows=table(x/"physical.tsv")
    matched=table(x/"matched.tsv")
    arms={arm:[r for r in matched if r["arm"]==arm] for arm in "PUN"}
    rules={}
    for arm in arms:
        for j,t in enumerate(("A","B")):
            data=table(x/arm/f"{t}.tsv")
            start=0
            for i,r in enumerate(arms[arm]):
                n=int(r["mate" if j else "anchor"]).bit_count()
                rules[arm,i,t]={tuple(int(v,16) for v in m.values()) for m in data[start:start+n]}
                start+=n
            assert start==len(data)
    proof=[]
    samples={629:set(),630:set()}
    folder=x/"literal"
    folder.mkdir(exist_ok=True)
    for r in rows:
        arm=r["arm"]
        i=int(r["row"])
        sets={}
        for tag in ("old","a","b","ab","bank_old","bank_b"):
            if r[tag]=="-":
                assert arm!="P" and tag.startswith("bank_")
                continue
            clades=parse(r[tag])
            tree=e.read(clades)
            price=e.score(tree)
            assert price==629+int(tag in ("b","ab") and arm!="N")
            samples[price].add(clades)
            sets[tag]={n.rule for n in nodes(tree) if n.left}
            if i==0:
                e.export(tree,folder/f"{arm}-{tag}.pb")
        old,a,b,ab=(sets[t] for t in ("old","a","b","ab"))
        assert len(a-old)==len(b-old)==2 and len(ab-old)==4
        assert ab-old==(a-old)|(b-old)
        assert old-ab==(old-a)|(old-b)
        assert rules[arm,i,"A"]<=a-old and rules[arm,i,"B"]<=b-old
        same=-1
        if arm=="P":
            assert b-old==sets["bank_b"]-sets["bank_old"]
            same=len(sets["bank_old"]-old)
            assert same>0
        record=arms[arm][i]
        proof.append([arm,i,record["probe"],record["bank_probe"],same])
    e.verify(samples)
    with (x/"literal.tsv").open("w") as stream:
        writer=csv.writer(stream,delimiter="\t",lineterminator="\n")
        writer.writerow("arm row probe bank_probe changed_parent_splits".split())
        writer.writerows(proof)
    print("Physical comparisons",len(proof),"distinct Sankoff checks",e.work["verified"])


if __name__=="__main__":
    if not __debug__:
        sys.exit("assertions required")
    run(*map(Path,sys.argv[1:]))
