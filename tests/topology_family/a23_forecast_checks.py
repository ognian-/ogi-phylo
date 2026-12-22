"""Small independent modular consistency tests and proof mutation checks."""
from itertools import product
from pathlib import Path
from random import Random
import sys
from types import SimpleNamespace
from a19_repack import check, records
from a19_repack_rows import CAP, DEN
from a21_integral import price, relief
from a23_forecast_circuits import binary, equations, pack, replay, ternary


def known_optimum(rows, copies, weights):
    b = SimpleNamespace(copies=copies,base=0)
    box = {j:(0,1) for j in copies}
    feasible = []
    for values in product((0,1),repeat=len(copies)):
        z = dict(zip(copies,values,strict=True))
        if all(sum(z[i]*a for i,a in body)>=rhs for body,rhs in rows):
            feasible.append(sum(z[i]*v for i,v in copies.items()))
    objective = min(feasible)
    start = price(b,rows,box,weights)
    terms = equations(b,rows,box,weights)
    value,proof = pack(terms,DEN)
    check(start==relief(b,rows,box,weights) and value==replay(terms,proof)>0 and
          start+value==DEN*objective,"missed integral optimum")


def rejects(terms,text):
    try:
        replay(terms,text)
    except AssertionError:
        return
    raise AssertionError("invalid packing accepted")


def test():
    triangle = [(5,((1,1),(2,1)),1),(6,((1,1),(3,1)),1),(7,((2,1),(3,1)),1)]
    odd = [(4,((4,2),(5,1)),1),(4,((4,1),(5,2)),1)]
    terms = triangle+odd
    value,proof = pack(terms,8)
    check(value==9 and replay(terms,proof)==9,"failed mixed packing")
    rejects(terms,"2,6,1,2,3")
    rejects(terms,"2,3,1,2,3;2,3,1,2,3")
    rejects(terms,"2,1,1,2")
    rejects(terms,"3,1,4,-5")
    rejects(terms,"3,1,4,4,5")
    known_optimum([(body,rhs) for _,body,rhs in triangle],{1:1,2:1,3:1},
                  {j:DEN//2 for j in range(3)})
    known_optimum([(((1,2),(2,1)),1),(((1,1),(2,2)),1)],{1:3,2:3},{0:DEN,1:DEN})
    b = SimpleNamespace(copies={1:1,2:2,3:1})
    equations1 = equations(b,[(((1,1),(2,2),(3,2)),7)],{1:(1,1),2:(1,3),3:(0,3)},{0:DEN})
    check(equations1==[(DEN,((2,2),(3,2)),6),(DEN,((3,1),),3)],"upper endpoint or substitution")
    random = Random(2319)
    for prime,method in ((2,binary),(3,ternary)):
        for _ in range(100):
            n = random.randint(1,4)
            rows = [(random.randint(1,9),tuple((i,random.randint(1,5)) for i in range(1,n+1)
                    if random.randrange(3)),random.randint(0,7)) for _ in range(random.randint(1,7))]
            possible = any(all((sum(z[i-1]*v for i,v in row)-b)%prime==0 for _,row,b in rows)
                           for z in product(range(prime),repeat=n))
            ids = method(rows,list(range(len(rows))))
            check(bool(ids)!=possible,"wrong modular feasibility")
            if ids:
                check(replay(rows,",".join(map(str,(prime,1,*ids))))==1,"invalid diagonalization")
            value,cert = pack(rows,1000)
            check(value==replay(rows,cert),"failed packing check")
    print("verified 200 modular systems, mixed capacities and five mutations")


def completed(run):
    support,ternary = set(),set()
    leaves = missing = 0
    for part in ("primary","97","385"):
        strict = {r["rank"] for r in records(run/f"integer-{part}.tsv") if r["closed"]=="1"}
        for r in records(run/f"integer-{part}-steps.tsv"):
            start = int(r["numerator"])
            end = start+int(r["bonus"])
            if r["rank"] not in strict or not start<=CAP*DEN<end:
                continue
            leaves += 1
            support.add(r["rank"])
            credit = sum(int(t.split(",")[1]) for t in r["circuits"].split(";") if t.startswith("3,"))
            if end-credit<=CAP*DEN:
                missing += 1
                ternary.add(r["rank"])
    controls = list(records(run/"d10-forecast-plain.tsv"))
    check(support=={r["rank"] for r in controls} and len(support)==len(controls),
          "uncompared proof")
    check((leaves,missing,len(ternary))==(19,6,5),"changed ternary attribution")
    print("verified matched controls and ternary attribution on completed trees")


if __name__=="__main__":
    if len(sys.argv)==1:
        test()
    else:
        completed(Path(sys.argv[1]))
