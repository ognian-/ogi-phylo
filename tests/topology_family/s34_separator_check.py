"""Small independent readbacks in addition to the complete file pin checks."""
from functools import cache
from pathlib import Path
import sys
from tempfile import TemporaryDirectory

from optimal import check
from s32_separator_cases import Case,data
from s34_separator_lab import Panel,check_run,parse_tree,table
from s34_separator_fan import prefixes,ranges,weighted
from s34_separator_large import all_hidden
from s34_separator_min import fitch,schedules


def validate(out,root,work):
    def records(name):
        return table(out/f"s34-separator-{name}.tsv")

    @cache
    def load(name):
        z=Panel(work,root,name)
        check(z.path.read_bytes()==(out/"inputs"/z.path.name).read_bytes(),"changed input")
        return z

    def replay(row,folder,label,z,show=(),hide=()):
        a,b=int(row["a"],16),int(row["b"],16)
        raw=(out/folder/f"{z.name}-{label}.tsv").read_bytes()
        rec=check_run(raw,z,a,b,show,hide,True)
        check(rec.total==int(row["trees"]) and rec.digest==row["sha256"],"wrong receipt")
        return rec

    def parse(text):
        return set(parse_tree(text)) if text!="-" else set()

    for row in records("fan"):
        d=int(row["degree"])
        check(int(row["base_ranges"])==ranges(d) and int(row["base_prefix"])==prefixes(d),
              "wrong size prediction")
        if d>62 or row["status"]!="ok":
            continue
        label=row["index"]
        z=load(row["case"])
        rec=replay(row,"fan",label,z)
        e={"rule":1,"three":1,"two":2}.get(label,3)
        mass,x,y=[k*(3 if label=="three" else 1) for k in weighted(d,e)]
        check(mass==rec.total and all(rec.supports[m]==(x if m.bit_count()==5 else y)
              for m in z.marks),"weighted fan discrepancy")

    for row in records("large"):
        if int(row["tips"])>256:
            continue
        z=load(row["case"])
        label=row["query"]
        rec=replay(row,"large",label,z,hide=z.weak)
        v=z.edge.index(int(row["edge"],16))
        mass=all_hidden(z,v)[("sigma","side","split").index(label)]
        check(mass==rec.total,"wrong all-hidden conditional")

    for row in records("conditions"):
        if row["case"].endswith("-1024") or int(row["signed"])>1000:
            continue
        z=load(row["case"])
        show,hide=map(parse,(row["present"],row["absent"]))
        rec=replay(row,"large",row["test"],z,show,hide)
        signed,w=z.calculate(int(row["a"],16),int(row["b"],16),present=show,absent=hide)
        check(rec.total==signed and w==int(row["signed"]),"wrong signed sum")

    known={}
    for n in range(2,7):
        panels=[]
        for i,(parents,extra) in enumerate(schedules(n)):
            name=f"mini-{n}-{i}"
            z=Panel(work,root,name,generated=Case(name,data(parents,extras=extra)))
            check(z.path.read_bytes()==(out/"inputs"/z.path.name).read_bytes(),"changed census")
            panels.append(z)
        for z,names in zip(panels,fitch(n,panels),strict=True):
            known[z.name]=z,names
    for row in records("minima"):
        z,trees=known[row["case"]]
        features=parse_tree(row["masks"])
        names=[t for t in trees if all(c=="?" or (c=="+")==bool(m in t)
               for c,m in zip(row["lock"],sorted(z.marks),strict=True))]
        hits=[sum(m in t or m.bit_count()==1 for t in names) for m in features]
        check(len(names)==int(row["trees"]) and min(hits)>0 and
              hits==list(map(int,row["supports"].split(","))) and
              not any(all(m in t or m.bit_count()==1 for m in features) for t in names),
              "missing obstruction")
        for m,t in zip(features,row["witnesses"].split(";"),strict=True):
            physical=parse_tree(t)
            check(physical in names and (m in physical or m.bit_count()==1),"wrong witness")


if __name__=="__main__":
    with TemporaryDirectory() as work:
        validate(Path(sys.argv[1]),Path(sys.argv[2]),Path(work))
