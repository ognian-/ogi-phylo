"""Reconcile prospective paired cases, receiver arms and independent witnesses."""
import csv
import json
from collections import Counter
from pathlib import Path
import sys
from a15_founder import Experiment, nodes, parse
from b17_rectangles import digest
from b18_rectangles import table
from signals import measurements


def write(x,file,fields,rows):
    with (x/file).open("w") as stream:
        writer=csv.writer(stream,delimiter="\t",lineterminator="\n")
        writer.writerow(fields.split())
        writer.writerows(rows)


def check_pairs(x,v):
    matched=table(x/"matched.tsv")
    coverage=table(x/"coverage.tsv")
    summary=[]
    grades=[]
    distinct=set()
    caps=None
    for arm in "PUNB":
        data=x/arm
        offers=[p for p in matched if p["arm"]==arm]
        observations=table(data/"paths.tsv")
        for p,q in zip(offers,observations,strict=True):
            assert p["probe"]==q["probe"]
            assert (int(p["bank_probe"])!=4294967295)==(arm=="P")
            assert int(q["new_a"])==int(p["anchor"]).bit_count()
            assert int(q["new_b"])==int(p["mate"]).bit_count()
            if arm!="B":
                assert p["probe"] not in distinct
                distinct.add(p["probe"])
        prices=Counter((q["new_a"],q["new_b"]) for q in observations)
        if caps is None:
            caps=prices
        if arm!="B":
            assert prices==caps
        count=table(data/"attribution.tsv")[0]
        old,a,b,joint,n=map(int,count.values())
        assert old==v["old"] and old+a+b+joint==n==v[arm]
        outcomes=table(data/"compatibility.tsv")
        def total(k):
            return sum(int(p[k]) for p in outcomes)
        assert not total("capped")
        assert total("unavailable")+total("joint")+total("conflict")==len(offers)
        records=table(data/"activation.tsv")
        for r,t in zip(records,"ab",strict=True):
            assert int(r["purchased"])==sum(int(p["new_"+t]) for p in observations)
            assert int(r["in_winner"])==int(r["solo"])+int(r["activated_by_other"])
        left,right=records
        summary.append([arm,len(offers),left["purchased"],right["purchased"],left["in_winner"],
                        right["in_winner"],total("unavailable"),total("conflict"),total("joint"),a,b,joint,n-old])
        if arm=="N":
            assert total("joint")==len(offers)
            continue
        tests={int(r["package"]):int(r["joint"]) for r in table(data/"uphill.tsv")}
        assert sum(tests.values())==total("joint")
        assert len(tests)==total("joint")+total("conflict")
        rows=[r for r in coverage if r["arm"]==arm]
        registry=Counter()
        for i,(r,p) in enumerate(zip(rows,observations,strict=True)):
            assert int(r["row"])==i and r["size"]==p["new_b"]
            level="certified" if r["certified"]==r["size"] else (
                "observed" if r["observed"]==r["size"] else "partial" if int(r["observed"]) else "absent")
            if level=="certified":
                assert i in tests
            if arm=="P":
                assert level=="certified"
            registry[level,tests.get(i,-1)]+=1
        for level in ("certified","observed","partial","absent"):
            vals=[registry[level,j] for j in (-1,0,1)]
            grades.append([arm,level,sum(vals),*vals])
    write(x,"pairs.tsv","arm offers paid_a paid_b active_a active_b missing conflict joint a_only b_only both gain",summary)
    write(x,"diagnostic.tsv","arm evidence offers missing conflict joint",grades)


def check_receivers(x,v):
    counts=table(x/"ranks.tsv")
    assert {r["arm"] for r in counts}==set("LRJDE")
    rows=[]
    for r in counts:
        name=r["arm"]
        with (x/(name+".tsv")).open() as stream:
            paid=sum(1 for _ in stream)-1
        assert paid==int(r["one"])+2*int(r["two"])
        if name=="E":
            continue
        assert int(r["one"])==int(r["two"])==32768
        rows.append([name,paid,v[name]-v["old"],v["ranked"]-v["ranked-without-"+name]])
    write(x,"effects.tsv","arm slots gain loss_if_removed",rows)
    for r in table(x/"bins.tsv"):
        menu,old,shared,a,b,joint=r.values()
        old,shared,a,b,joint=map(int,(old,shared,a,b,joint))
        assert old==v["old"]
        one,two,both=("R","J","RJ") if menu=="RJ" else ("ranked-and-pairs","extra","full")
        assert v[one]==old+shared+a and v[two]==old+shared+b
        assert v[both]==old+shared+a+b+joint
    assert v["full"]>=v["neutral"]>=v["ranked"]


def witnesses(x,e):
    selected={}
    for arm in "PUNB":
        for r in table(x/arm/"witnesses.tsv"):
            tag=arm+"-"+r["kind"]
            selected[tag]=parse(r["clades"])
            if r["kind"] not in ("same-package","uphill-package"):
                continue
            j=int(r["package"])
            routes=table(x/arm/"paths.tsv")
            tree=e.read(selected[tag])
            used={t.rule for t in nodes(tree) if t.left}
            for c in "ab":
                rows=table(x/arm/(c.upper()+".tsv"))
                pos=sum(int(p["new_"+c]) for p in routes[:j])
                stop=pos+int(routes[j]["new_"+c])
                required={tuple(int(k,16) for k in p.values()) for p in rows[pos:stop]}
                assert required and required<=used
    for r in table(x/"samples.tsv"):
        selected[r["kind"]]=parse(r["clades"])
    folder=x/"witnesses"
    folder.mkdir(exist_ok=True)
    for tag,masks in selected.items():
        t=e.read(masks)
        assert e.score(t)==629
        e.export(t,folder/(tag+".pb"))
    e.verify({629:list(selected.values())})


def main(x,root):
    oldroot=root/"larch3-A21-B21.zMYXFzug/enrichment/wave"
    v={r["arm"]:int(r["count"]) for r in table(x/"counts.tsv")}
    assert v["old"]==int(table(oldroot/"batches.tsv")[0]["optimum"])
    assert list(map(int,(x/"product.tsv").read_text().split()))[15:18]==[v["old"],0,v["full"]-v["old"]]
    result=json.loads((x/"full/RESULT.json").read_text())
    batch=table(x/"full/batches.tsv")[0]
    assert int(batch["best"])==result["score"]==629 and result["complete"]
    assert v["full"]==int(batch["optimum"])==int(result["named_count"])
    e=Experiment(root)
    sample=x/"full/restricted.pb"
    assert result["witness_sha256"]==digest(sample)
    assert measurements(sample,e.ranks,e.identity,e.columns)[0]==629
    check_pairs(x,v)
    check_receivers(x,v)
    witnesses(x,e)
    counters=[]
    for op in ("produce","verify"):
        m=json.loads((x/f"full.{op}.json").read_bytes())
        assert m["complete"]
        counters.append([op,v["full"],batch["splits"],batch["joins"],batch["live_states"],
                         batch["live_rules"],m["work"],m["peak_bytes"],m["elapsed_ns"]])
    write(x,"meters.tsv","op count splits joins states products work bytes elapsed_ns",counters)
    files=[f.name for f in x.glob("*.tsv") if f.name not in ("meters.tsv","pins.tsv")]
    files+=["protocol.txt","coverage.txt","coverage.sha256","lock.sha256","full/batches.tsv",
            "full/restricted.tsv","full/restricted.pb","full/menu-inputs.tsv"]
    for folder in ("P","U","N","B","literal","witnesses"):
        files.extend(folder+"/"+p.name for p in (x/folder).iterdir() if p.suffix in (".pb",".tsv"))
    write(x,"pins.tsv","file sha256",[(name,digest(x/name)) for name in sorted(files)])
    print("B22 physical checks",e.work["verified"],"ratio",v["full"]/v["old"])


if __name__=="__main__":
    if not __debug__:
        sys.exit("assertions required")
    main(*map(Path,sys.argv[1:]))
