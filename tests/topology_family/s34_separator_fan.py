"""One exceptional arm, with contractions and a heterogeneous prefix control."""
from functools import lru_cache
from math import comb
from pathlib import Path
import sys

from optimal import check
from s32_separator_cases import Case,data
from s33_separator_oracle import D,prepare
from s34_separator_lab import Lab,Panel,checked,source,table


def prefixes(d):
    return 2*comb(d+4,4)+comb(d+3,3)+comb(d+2,3)


def ranges(d):
    return 8*comb(d+2,3)+comb(d+1,2)+3*comb(d,2)+4*d


@lru_cache(maxsize=None)
def weighted(d,e):
    # Signed inclusive transfers of each ordinary arm: 3,3,1,1,8.
    # Replace a distinguished arm by one with e named A and two C tips.
    prepare(4*d+3)
    c=12*D[e]
    r0,r1,rc=(2*e-1)*c//3,c,(3*(2*e-1)-1)*c//8
    total=ordinary=special=0
    for r in (0,1):
        for h in range(d+1-r):
            for m in range(1 if r else d+1-h):
                fixed=d-r-h-m
                value=comb(d,r)*comb(d-r,h)*comb(d-r-h,m)*8**r*3**fixed
                if m:
                    value*=-D[m]
                for u in range(fixed+1):
                    v=fixed-u
                    subtotal=value*comb(fixed,u)*D[2+h+u]*D[1+h+v]
                    yes=r0*u+r1*(v+m)
                    weight=yes+r1*h+rc*r
                    total+=subtotal*weight
                    special+=subtotal*yes
                    ordinary+=subtotal*(weight*(fixed+m)-yes)
    check(total%(12*d)==special%(12*d)==ordinary%(12*d*(d-1))==0,"fractional derivative")
    return total//(12*d),special//(12*d),ordinary//(12*d*(d-1))


def cases(lab):
    key="s33-separator-boundary.tsv"
    prior={int(r["degree"]):r for r in table(checked(source(lab.root)/key,key))}
    for d in (4,8,16,32,61,62,102,103):
        name=f"limit-{d}"
        generated=Case(name,data([0]*d,extras=[(i,x) for i in range(1,d+1) for x in "AC"]+[(1,"A")]))
        z=Panel(lab.out,lab.root,name,generated=generated if d not in prior else None)
        check(tuple(z.rows)==tuple(generated.rows),"changed fan")
        special,=[m for m in z.marks if m.bit_count()==5]
        i,j,k=[1<<i for i in range(z.n) if special & ~z.sigma & (1<<i)]
        if d in prior:
            row=prior[d]
            check(weighted(d,3)==tuple(int(row[k]) for k in
                           ("arithmetic_total","special_support","regular_support")),"old fan count")
            check(prefixes(d)+6*d==int(row["required_cells"]),"old fan cells")

        tasks=[("group",0,0,3,1,[])]
        if d<=8:
            tasks.append(("explicit",0,0,3,1,["--ungrouped"]))
        if d in (4,16,61,62):
            tasks.append(("prefix",0,0,3,1,["--prefix"]))
        if d in (4,62):
            tasks.extend([("two",i|j,0,2,1,[]),("three",i|j|k,0,1,3,[]),("rule",i,j|k,1,1,[])])
        for label,a,b,e,mult,flags in tasks:
            reject=None
            if label=="prefix" and prefixes(d)>1500000:
                reject="prefix limit"
            elif label=="group" and ranges(d)>1500000:
                reject="range limit"
            if reject:
                lab.execute(z,label,flags,expect=reject)
                outputs=("-",)*10
            else:
                r=lab.run(z,label,a,b,options_=flags,archive=True)
                total,support,other=(x*mult for x in weighted(d,e))
                check(r.total==total and r.supports=={m:(support if m==special else other)
                       for m in z.marks},"compressed fan or conditional support")
                if label=="group":
                    check(r.ranges==ranges(d) and not r.cells,"compressed positive ranges")
                if label=="prefix":
                    check(r.cells==prefixes(d),"prefix extent")
                outputs=(r.ranges,r.cells,r.adds,r.loose,r.largest,r.total,support,other,len(r.trees),r.digest)
            print(name,label,reject or "verified",flush=True)
            yield (name,d,z.n,z.score,label,f"{a:x}",f"{b:x}",ranges(d),prefixes(d),reject or "ok",*outputs)


if __name__=="__main__":
    out,root,tool=map(Path,sys.argv[1:])
    lab=Lab(tool,out,root,"fan")
    lab.publish("fan","case degree tips score index a b base_ranges base_prefix status ranges prefixes "
                "additions loose group trees special ordinary probes sha256",cases(lab))
    lab.done()
