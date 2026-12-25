"""Literal ambiguity and charge checks on the six ports and small controls."""
from argparse import ArgumentParser
from collections import Counter
from pathlib import Path
from random import Random
import subprocess
from campaign import table
from optimal import check
from u29_oracle import catalogue
from u29_region import PUB, encode
from u30_run import rows
from u30_suffix import expand
from u31_windows import Local
from u32_center import orient
from u35_walk import solve


def costs(t,col):
    # Sankoff with each allowed port observation costing zero.
    if len(t)==1:
        mask=col[t[0].bit_length()-1]
        return [0 if mask&(1<<i) else 999 for i in range(4)]
    a,b=(costs(s,col) for s in t[1:])
    x,y=min(a)+1,min(b)+1
    return [min(i,x)+min(j,y) for i,j in zip(a,b)]


def price(t,col):
    return min(d+int(not (col[-1]&(1<<j))) for j,d in enumerate(costs(t,col)))


def bank():
    for z in rows(PUB/"A34-B34/d10-distance-witnesses.tsv"):
        yield z["profile"],[list(map(lambda x:int(x,16),s)) for s in z["columns"].split(",")],z
    rng=Random("U35/mixed")
    for n in range(3,7):
        for j in range(36):
            # Include several ways to hit a column with a pair, and
            # collisions with a paid attachment mismatch.
            width=(1,3,7,17,20,32)[j%6]
            options=([1,1,1,2,2,2,3],[1,2,4,8,3,6,9,10,12,15],range(1,16))[j//12]
            cols=[[rng.choice(options) for _ in range(n+1)] for _ in range(width)]
            yield f"random-{n}-{j}",cols,None


def test(folder,dest):
    cases=list(bank())
    msg=""
    for key,cols,z in cases:
        msg+=f"{len(cols[0])} {len(cols)} "+" ".join(str(x) for row in zip(*cols) for x in row)+"\n"
    grades=subprocess.run([folder/"ports"],input=msg,text=True,capture_output=True,check=True)
    records=[]
    for (key,cols,z),line in zip(cases,grades.stdout.splitlines(),strict=True):
        count,probes,*q=map(int,line.split())
        n=len(cols[0])-1
        names=list(catalogue(n))
        matrix=[[price(t,c) for t in names] for c in cols]
        values=[sum(v) for v in zip(*matrix)]
        floor=sum(map(min,matrix))
        best=min(values)
        winners={t for t,k in zip(names,values) if k==best}
        words=[bytes(row).hex()[1::2] for row in zip(*cols)]
        R=Local(dict(region=key,panel="mixed",n=n,offset=0,width=len(cols),above=words[-1],
                     tips=",".join(words[:-1]),start=encode(names[0])))
        check([R.price(t) for t in names]==values,"physical Sankoff discrepancy")
        used=set()
        pairs=[]
        for i,j,ci,cj in zip(*[iter(q)]*4,strict=True):
            check(i!=j and not used.intersection((i,j)) and
                  min(x+y for x,y in zip(matrix[i],matrix[j]))>=3,"overlap or compatible pair")
            for k,colors in ((i,ci),(j,cj)):
                hits=0
                for m in range(1,16):
                    if m.bit_count()==2 and all(m&v for v in cols[k]):
                        hits|=m
                check(min(matrix[k])==1 and hits==colors,"bad payment exemption")
            used.update((i,j))
            pairs.append(f"{i+1}-{j+1}")
        check(len(pairs)==count and floor+count<=best and probes==30*count,"invalid pack")
        base=int(z["base"]) if z else 0
        if z:
            spectrum=",".join(f"{base+k}={v}" for k,v in sorted(Counter(values).items()))
            check((floor+base,best+base,len(winners),spectrum)==
                  (int(z["site"]),int(z["best"]),int(z["winners"]),z["spectrum"]),"port replay")
        work=[]
        for mode,strict in ((0,False),(1,False),(1,True)):
            cap=best if strict else R.score
            meta,spent,lines,_=solve(folder,R,mode,cap,100000000,strict)
            family={orient(t,R.all+1) for t in expand(lines,str(len(lines)),2*R.all+1)}
            check(family==winners and meta["price"]==best and meta["count"]==len(winners)
                  and bool(meta["empty"])==strict,"wrong mixed family")
            cut,bill,partial,_=solve(folder,R,mode,cap,spent-1,strict)
            check(not partial and not cut["count"] and bill<spent and
                  bool(cut["empty"])==strict,"non-atomic partial result")
            work.append(spent)
        records.append((key,n+1,len(cols),base+floor,",".join(pairs) or "-",base+floor+count,base+best,
                        len(names),len(winners),probes,*work))
    print("checked",len(records),"ports reached",sum(int(z[5]==z[6]) for z in records[:18]),"of 18")
    table(dest/"u35-ports.tsv","case ports width floor pairs bound best names count probes plain mixed strict",records)


if __name__=="__main__":
    p=ArgumentParser(description=__doc__)
    p.add_argument("folder",type=Path)
    p.add_argument("dest",type=Path)
    a=p.parse_args()
    test(a.folder,a.dest)
