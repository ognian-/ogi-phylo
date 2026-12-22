"""Reconcile panel intersections and physical prices independently of donor IDs."""
from collections import Counter
import csv
import json
from pathlib import Path
import sys
from a15_founder import Experiment, nodes, parse
from b17_rectangles import digest
from b18_rectangles import table
from signals import measurements


def write(work, tag, fields, rows):
    with (work / f"{tag}.tsv").open("w") as stream:
        writer=csv.writer(stream,delimiter="\t",lineterminator="\n")
        writer.writerow(fields.split())
        writer.writerows(rows)


def counts(work, name):
    return {r["arm"]:int(r["count"]) for r in table(work / f"{name}.tsv")}


def receipt(work,e,old,new,tag,prefix,files):
    result=json.loads((work/tag/"RESULT.json").read_bytes())
    proof=work/tag/"restricted.pb"
    assert result["complete"] and result["score"]==629 and int(result["named_count"])==new
    assert digest(proof)==result["witness_sha256"]
    assert measurements(proof,e.ranks,e.identity,e.columns)[0]==629
    batch=table(work/tag/"batches.tsv")[0]
    assert int(batch["optimum"])==new and int(batch["best"])==629
    p=prefix+"product.tsv"
    assert list(map(int,(work/p).read_text().split()))[15:18]==[old,0,new-old]
    files.extend([p,tag+"/menu-inputs.tsv",tag+"/batches.tsv",tag+"/restricted.tsv",tag+"/restricted.pb"])
    for op in ("produce","verify"):
        m=json.loads((work/f"{tag}.{op}.json").read_bytes())
        assert m["complete"]
        yield [tag,op,new,batch["splits"],batch["joins"],batch["live_states"],batch["live_rules"],
               m["work"],m["peak_bytes"],m["elapsed_ns"]]


def rules(path):
    return {tuple(int(v,16) for v in r.values()) for r in table(path)}


def packages(work,e,files):
    result=counts(work,"counts")
    old=result["old"]
    paths=table(work/"paths.tsv")
    policy=[]
    evidence=[]
    overlapping={}
    proof=[]
    budget=None
    for arm in "NURS":
        block=work/arm
        files.extend([arm+t+".tsv" for t in "ab"])
        for f in sorted(block.glob("*.tsv")):
            files.append(arm+"/"+f.name)
        rows=[r for r in paths if r["arm"]==arm]
        costs=Counter((r["new_a"],r["new_b"]) for r in rows)
        if budget is None:
            budget=costs
        assert budget==costs
        base,a,b,both,n=map(int,table(block/"attribution.tsv")[0].values())
        assert base==old and old+a+b+both==n==result[arm]
        queries=table(block/"compatibility.tsv")
        def total(k):
            return sum(int(r[k]) for r in queries)
        assert not total("capped") and total("unavailable")+total("joint")+total("conflict")==len(rows)
        x,y=table(block/"activation.tsv")
        for t,r in zip("ab",(x,y)):
            assert sum(int(p[f"new_{t}"]) for p in rows)==int(r["purchased"])
            assert int(r["in_winner"])==int(r["solo"])+int(r["activated_by_other"])
        policy.append([arm,len(rows),x["purchased"],y["purchased"],a,b,both,n-old,total("joint"),
                       total("conflict"),total("unavailable"),x["in_winner"],y["in_winner"],
                       x["activated_by_other"],y["activated_by_other"]])
        if arm in "US":
            accepted={int(r["package"]):int(r["joint"]) for r in table(block/"uphill.tsv")}
            for i,r in enumerate(rows):
                result_at_probe=(int(int(r["seen_neutral"])>0),accepted.get(i,-1))
                known=overlapping.setdefault(r["probe"],result_at_probe)
                assert known==result_at_probe
            for flag in (1,0):
                subset=[i for i,p in enumerate(rows) if int(int(p["seen_neutral"])>0)==flag]
                evidence.append([arm,flag,len(subset),sum(i in accepted for i in subset),
                                 sum(accepted.get(i,0) for i in subset)])
        else:
            assert total("joint")==len(rows)
        example=table(block/"witnesses.tsv")[0]
        k=int(example["package"])
        paired=table(block/("uphill-paired.tsv" if arm in "US" else "paired.tsv"))[0]
        assert int(paired["package"])==k and int(paired["count"])>0
        clades=parse(example["clades"])
        tree=e.read(clades)
        assert e.score(tree)==629
        physical={t.rule for t in nodes(tree) if t.left}
        for t in "ab":
            start=sum(int(p[f"new_{t}"]) for p in rows[:k])
            stop=start+int(rows[k][f"new_{t}"])
            selected=table(work/f"{arm}{t}.tsv")[start:stop]
            assert selected and {tuple(int(v,16) for v in r.values()) for r in selected} <= physical
        e.export(tree,work/f"{arm}.pb")
        files.append(f"{arm}.pb")
        proof.append([arm,k,rows[k]["probe"],paired["physical"],paired["splits"],paired["count"]])
    e.verify({629:[parse(table(work/arm/"witnesses.tsv")[0]["clades"]) for arm in "NURS"]})
    for flag in (1,0):
        labels=[y for k,y in overlapping.values() if k==flag]
        evidence.append(["distinct_probes",flag,len(labels),sum(y>=0 for y in labels),labels.count(1)])
    write(work,"policies","arm packages paid_a paid_b a_only b_only both gain cooccur conflict missing "
          "live_a live_b needs_b needs_a",policy)
    write(work,"evidence","arm alternate packages all_individual cooccur",evidence)
    write(work,"examples","arm package probe physical splits count",proof)
    assert result["matched"]>old and result["full"]>=result["full_without_uphill"]>=result["extra"]
    distinct=int(table(work/"reach.tsv")[0]["distinct_splits"])
    assert sum(int(r["added"]) for r in table(work/"full/menu-inputs.tsv")[3:])==distinct
    files.extend(["paths.tsv","selection.tsv","prices.tsv","physical.tsv","extra.tsv","reach.tsv",
                  "counts.tsv","policies.tsv","evidence.tsv","examples.tsv"])
    files.extend(f"physical/{p.name}" for p in sorted((work/"physical").glob("*.pb")))
    return result


def wave(work,e,files):
    v=counts(work,"wave-counts")
    old,shared,f,a,j=map(int,table(work/"wave-bins.tsv")[0].values())
    assert old==v["full"] and old+shared+f==v["frozen"] and old+shared+a==v["adaptive"]
    assert sum((old,shared,f,a,j))==v["wave"]
    side=[set(),set()]
    receipts=table(work/"wave-selection.tsv")
    budgets=set()
    for i,tag in enumerate(("F0","F1","F2","A0","A1","A2")):
        path=tag+".tsv"
        files.append(path)
        got=rules(work/path)
        selected=[r for r in receipts if r["arm"]==tag]
        budgets.add(tuple((r["draws"],r["size"],r["taken"]) for r in selected))
        assert len(got)==sum(int(r["size"])*int(r["taken"]) for r in selected)
        side[i//3].update(got)
        assert v["wave"]>=v[f"without-{tag}"]>=old
    assert len(budgets)==1
    samples=[]
    for row in table(work/"wave-samples.tsv"):
        masks=parse(row["clades"])
        tree=e.read(masks)
        assert e.score(tree)==629
        used={n.rule for n in nodes(tree) if n.left}
        needs=[bool((used&side[k])-side[1-k]) for k in (0,1)]
        assert int(row["package"])==int(needs[0])+2*int(needs[1])
        samples.append(masks)
        name="wave-"+row["kind"]+".pb"
        e.export(tree,work/name)
        files.append(name)
    e.verify({629:samples})
    files.extend(["wave-selection.tsv","wave-draws.tsv","wave-counts.tsv","wave-bins.tsv","wave-samples.tsv"])
    return v


def reordered(work,root):
    a=root/"larch3-A19-B19.eMcgLgLA/enrichment/third/batches.tsv"
    prior=int(table(a)[-1]["optimum"])
    mixed=counts(work,"counts")
    wave_counts=counts(work,"wave-counts")
    old=mixed["old"]
    b=int(table(work/"S/attribution.tsv")[0]["B_only"])
    expected=[prior,old+b,mixed["S"],wave_counts["A2"],wave_counts["wave"]]
    names=["third","S_second_only","S","A2","wave"]
    rows=table(work/"test/menu-updates.tsv")
    assert [int(r["named_count"]) for r in rows]==expected
    assert [int(r["score"]) for r in rows]==[629]*len(names)
    m=json.loads((work/"test.produce.json").read_bytes())
    assert m["complete"]
    info=json.loads((work/"test/RESULT.json").read_bytes())
    assert int(info["named_count"])==expected[-1] and info["score"]==629 and info["update_menu"]
    write(work,"test-cuts","arm score count joins refreshed exterior_only work",
          [[name,r["score"],r["named_count"],r["joins"],r["repriced"],r["exterior_only"],r["work"]]
           for name,r in zip(names,rows,strict=True)])
    write(work,"test-pins","file sha256",[(name,digest(work/name)) for name in
          ("test-cuts.tsv","test/menu-inputs.tsv","test/menu-updates.tsv","test/restricted.tsv",
           "test/restricted.pb")])
    print("native prefix controls",len(rows),"work",m["work"],"peak bytes",m["peak_bytes"])


def main(work,root,stage):
    if stage=="test":
        return reordered(work,root)
    e=Experiment(root)
    files=[]
    prior=root/"larch3-A20-B20.Y4qyDlQF/enrichment/AB"
    old=int(table(prior/"batches.tsv")[0]["optimum"])
    full=counts(work,"counts")["full"]
    if stage=="full":
        assert packages(work,e,files)["old"]==old
        meters=list(receipt(work,e,old,full,"full","",files))
    else:
        v=wave(work,e,files)
        assert v["full"]==full
        meters=list(receipt(work,e,full,v["wave"],"wave","wave-",files))
    write(work,stage+"-meters","stage op count splits joins states products work bytes elapsed_ns",meters)
    write(work,stage+"-pins","file sha256",[(name,digest(work/name)) for name in sorted(files)])
    print(stage,"exact attribution and literal checks passed")


if __name__=="__main__":
    if not __debug__:
        sys.exit("assertions required")
    main(Path(sys.argv[1]),Path(sys.argv[2]),sys.argv[3])
