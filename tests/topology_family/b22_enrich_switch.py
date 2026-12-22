"""Find the sole activation on the broad arm and isolate the two purchases."""
import csv
import json
import mmap
from pathlib import Path
import sys
from b18_rectangles import table
from b17_rectangles import digest


def rows_with(path,key):
    with path.open("rb") as stream,mmap.mmap(stream.fileno(),0,access=mmap.ACCESS_READ) as data:
        start=0
        while (pos:=data.find(key,start))>=0:
            begin=data.rfind(b"\n",0,pos)+1
            start=data.find(b"\n",pos)+1
            assert start>0
            fields=data[begin:start-1].split(b"\t")
            if key in fields:
                yield fields


def inventory(x):
    folder=x/"switch"
    lower,upper=table(folder/"source.tsv")
    key=lower["parent"].encode()
    assert lower["parent"] in (upper["left"],upper["right"])
    owned=list(map(Path,(x/"full.list").read_text().splitlines()))
    assert len(owned)==31
    alternatives=[]
    for path in owned:
        for fields in rows_with(path,key):
            assert path.parent==x/"B"
            arm=path.stem
            record=lower if arm=="A" else upper
            p,a,b=(k.decode() for k in fields)
            alternatives.append([arm,record["package"],"lower" if p==lower["parent"] else "upper",
                                 int(p,16).bit_count(),int(a,16).bit_count(),int(b,16).bit_count(),p,a,b])
    assert len(alternatives)==4
    assert {(arm,edge) for arm,_,edge,*_ in alternatives}=={
        ("A","lower"),("A","upper"),("B","lower"),("B","upper")}
    paths=table(x/"B/paths.tsv")
    for arm,package,_,_,_,_,p,a,b in alternatives:
        pos=int(package)
        i=sum(int(row["new_"+arm.lower()]) for row in paths[:pos])
        assert paths[pos]["new_"+arm.lower()]=="2"
        assert (p,a,b) in [tuple(r.values()) for r in table(x/"B"/(arm+".tsv"))[i:i+2]]
    with (folder/"middle.tsv").open("w") as stream:
        writer=csv.writer(stream,delimiter="\t",lineterminator="\n")
        writer.writerow("side package direction tips n_left n_right parent left right".split())
        writer.writerows(alternatives)
    # Even in the entire enlarged grammar, only A's lower survives.
    chart=x/"full/restricted.tsv"
    (row,)=rows_with(chart,key)
    assert row[1]==key and b"," not in row[3]
    for idx,tag in zip(row[3].split(b"/"),("left","right"),strict=True):
        assert any(r[0]==idx and r[1]==lower[tag].encode()
                   for r in rows_with(chart,lower[tag].encode()))


def find(x):
    b=x/"B"
    rows=[r for r in table(b/"witnesses.tsv") if r["kind"]=="B-needs-A"]
    (w,)=rows
    assert int(table(b/"activation.tsv")[1]["activated_by_other"])==1
    front={1<<i for i in range(297)}
    labels=sorted(int(v,16) for v in w["clades"].split(","))
    selected=set()
    for m in labels+[(1<<297)-1]:
        a,z=sorted(v for v in front if (m&v)==v)
        assert not a&z and a|z==m
        front.difference_update((a,z))
        front.add(m)
        selected.add((m,a,z))
    paths=table(b/"paths.tsv")
    picked={}
    records=[]
    for arm in "AB":
        rules=table(b/(arm+".tsv"))
        idx=0
        for j,r in enumerate(paths):
            for _ in range(int(r["new_"+arm.lower()])):
                entry=rules[idx]
                split=tuple(int(value,16) for value in entry.values())
                if split in selected:
                    assert arm not in picked
                    picked[arm]=split
                    records.append([arm,j,r["probe"],idx,*entry.values()])
                idx+=1
        assert idx==len(rules)
    assert len(records)==2 and records[1][1]==int(w["package"]) and records[0][1]!=records[1][1]
    assert picked["A"][0] in picked["B"][1:]
    folder=x/"switch"
    folder.mkdir(exist_ok=True)
    for name in ("source","two"):
        with (folder/(name+".tsv")).open("w") as stream:
            writer=csv.writer(stream,delimiter="\t",lineterminator="\n")
            if name=="source":
                writer.writerow("side package probe rule parent left right".split())
                writer.writerows(records)
            else:
                writer.writerow("parent left right".split())
                writer.writerows(row[4:] for row in records)
    print("isolated",[(r[0],r[1],r[2],r[3]) for r in records])


def check(x):
    folder=x/"switch"
    inventory(x)
    batch=table(folder/"native/batches.tsv")[0]
    values=table(folder/"counts.tsv")
    source={r["arm"]:int(r["count"]) for r in table(x/"counts.tsv")}
    effects=[]
    counts={}
    for label in ("old","broad","full"):
        v=counts[label]={r["menu"]:int(r["count"]) for r in values if r["context"]==label}
        assert v["both"]>=v["upper"]>=v["base"] and v["both"]>=v["lower"]>=v["base"]
        effect=v["both"]-v["lower"]-v["upper"]+v["base"]
        assert effect>0
        effects.append((label,v["upper"]-v["base"],effect,v["both"]-v["lower"]))
    assert counts["broad"]["both"]==source["B"] and counts["full"]["both"]==source["full"]
    v=counts["old"]
    assert v["base"]==v["upper"]==source["old"]
    assert v["both"]==int(batch["optimum"])>v["lower"]==v["base"]
    assert all(c["upper"]==c["base"] for c in counts.values())
    assert int(batch["best"])==629
    assert v["both"]<=source["B"]
    info=json.loads((folder/"native/RESULT.json").read_bytes())
    assert info["complete"] and info["score"]==629 and int(info["named_count"])==v["both"]
    assert digest(folder/"native/restricted.pb")==info["witness_sha256"]
    with (folder/"effects.tsv").open("w") as stream:
        writer=csv.writer(stream,delimiter="\t",lineterminator="\n")
        writer.writerow("context upper_without_lower both_required upper_support".split())
        writer.writerows(effects)
    with (folder/"pins.tsv").open("w") as stream:
        print("file","sha256",sep="\t",file=stream)
        for tag in ("source.tsv","two.tsv","middle.tsv","counts.tsv","effects.tsv","native/batches.tsv","native/menu-inputs.tsv",
                    "native/restricted.tsv","native/restricted.pb"):
            print(tag,digest(folder/tag),sep="\t",file=stream)
    print("rescued by both",v["both"]-v["lower"])


if __name__=="__main__":
    if not __debug__:
        sys.exit("assertions required")
    (find if sys.argv[2]=="find" else check)(Path(sys.argv[1]))
