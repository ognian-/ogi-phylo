"""Finite census of paid walk interactions. No quotient by starting tree.

A column mask names the C tips. The ancestor and the remaining tips are A.
Use literal Sankoff scores, including the edge to that fixed ancestor.
"""
from argparse import ArgumentParser
from hashlib import sha256
from itertools import combinations_with_replacement
from math import comb
from pathlib import Path
import subprocess
import numpy as np

from campaign import table
from optimal import check
from u29_oracle import catalogue
from u29_region import encode, nn, nodes, productions, project
from u34_walk import TRIPLES

LOCK = "ac5bad5ccf8180756e8fc09012b521182ef3d9df0cbb408623d5725be50be03f"


def feature_sets(t,rule):
    return set(productions(t)) if rule else {c[0] for c in nodes(t) if c!=t and len(c)==3}


def letter(t,mask):
    if len(t)==1:
        return (99,0) if t[0]&mask else (0,99)
    (a,c),(b,d) = (letter(k,mask) for k in t[1:])
    return min(a,c+1)+min(b,d+1),min(a+1,c)+min(b+1,d)


def score(t,m):
    a,c = letter(t,m)
    return min(a,c+1)


def text(masks):
    return ",".join(str(int(v)) for v in masks)


def alignment(n,masks):
    return ["".join("C" if m>>i&1 else "A" for m in masks) for i in range(n)]


class Panel:
    def __init__(self,n):
        self.n = n
        self.columns = [m for m in range(1<<n) if 2<=m.bit_count()<n]
        self.full = list(sorted(catalogue(n)))
        self.small = list(sorted(catalogue(n-1)))
        self.id = {t:k for k,t in enumerate(self.full)}
        self.fan = np.array([sorted(self.id[x] for x in nn(t)) for t in self.full])
        self.own = np.column_stack((np.arange(len(self.full)),self.fan))
        self.base,self.partial = (np.array([[score(t,m) for t in trees] for m in range(1<<n)],dtype=np.int16)
                                  for trees in (self.full,self.small))
        self.overlap = {}
        for rule in (False,True):
            source = [feature_sets(t,rule) for t in self.small]
            target = [feature_sets(project(t,((1<<(n-1))-1,)),rule) for t in self.full]
            self.overlap["rule" if rule else "clade"] = np.array(
                [[len(a&b) for b in target] for a in source],dtype=np.int16)

    def inputs(self,width):
        masks = np.array(list(combinations_with_replacement(self.columns,width)))
        check(len(masks)==comb(len(self.columns)+width-1,width),"missing binary multiset")
        prices = self.base[masks].sum(axis=1,dtype=np.int16)
        partial = self.partial[masks].sum(axis=1,dtype=np.int16)
        return masks,prices,partial


def measure(binary,n,masks,prices):
    # Time and scalar work never enter the join comparisons. Compute the
    # actual cost for every possible seed price on each named alignment.
    best = prices.min(axis=1)
    worst = prices.max(axis=1)
    count = (prices==best[:,None]).sum(axis=1)
    w = masks.shape[1]
    msg = "".join(f"{n} {w} {a} {b} {c} "+' '.join(map(str,row))+"\n"
                  for a,b,c,row in zip(best,worst,count,masks,strict=True))
    raw = subprocess.run([binary,TRIPLES],input=msg,stdout=subprocess.PIPE,check=True,encoding="ascii")
    receipts = raw.stdout.splitlines()
    fees = np.zeros((len(masks),int(worst.max())+1,2),dtype=np.int32)
    strict = np.empty(len(masks),dtype=np.int32)
    for i,(lo,hi,z) in enumerate(zip(best,worst,receipts,strict=True)):
        numbers = np.fromstring(z,sep=" ",dtype=np.int32)
        strict[i] = numbers[0]
        fees[i,lo:hi+1] = numbers[1:].reshape((-1,2))
    check((strict>0).all(),"empty strict charge")
    return best,count,fees,strict,sha256(raw.stdout.encode()).hexdigest()


def run(root):
    check(sha256((root/"registered.txt").read_bytes()).hexdigest()==LOCK,"unregistered tests")
    census,first = [],[]
    for n in (3,4,5):
        panel = Panel(n)
        d = panel.fan.shape[1]
        nt = len(panel.full)
        # Work after k offers, conditional on which seed wins. This
        # subtracts previously paid names in the second fan exactly once.
        work = np.empty((d+1,nt,nt),dtype=np.int16)
        for k in range(d+1):
            for j,initial in enumerate(panel.own[:,:k+1]):
                paid = set(initial)
                work[k,j] = [n*len(paid.union(fan)) for fan in panel.fan]
        for width in range(1,5):
            masks,price,partial = panel.inputs(width)
            best,volume,fees,strict,digest = measure(root/"batch",n,masks,price)
            optimal = price==best[:,None]
            a = np.arange(len(price))[:,None]
            t = np.arange(nt)[None,:]
            fan = price[:,panel.fan]
            after = np.minimum(price,fan.min(axis=2))
            def register(kind,hit,details):
                check(hit.shape==price.shape,"wrong population")
                total = int(hit.sum())
                census.append((kind,n,width,len(price),nt,price.size,int(hit.any(axis=1).sum()),total,digest))
                if total:
                    i,j=map(int,np.argwhere(hit)[0])
                    cols = list(map(int,masks[i]))
                    first.append((kind,n,width,text(cols),"A"*width,",".join(alignment(n,cols)),
                                  encode(panel.full[j]),int(price[i,j]),int(best[i]),int(volume[i]),
                                  details(i,j)))

            chosen = np.broadcast_to(t,price.shape)
            chosen_cost = price
            end = after
            spent = work[0,t,chosen]
            seed = np.zeros_like(optimal)
            budget = np.zeros_like(optimal)
            info = {}
            for k in range(1,d+1):
                change = fan[:,:,k-1]<chosen_cost
                chosen = np.where(change,panel.fan[:,k-1],chosen)
                nxt = after[a,chosen]
                paid = work[k,t,chosen]
                inversion = change & (nxt>end)
                for kind,events,previous in (("seed",inversion,seed),
                                             ("budget",inversion & (paid>spent),budget)):
                    fresh = events & ~previous
                    if fresh.any():
                        i,j=map(int,np.argwhere(fresh)[0])
                        value = (i,j,k,int(chosen_cost[i,j]),int(end[i,j]),int(spent[i,j]),
                                 int(fan[i,j,k-1]),int(nxt[i,j]),int(paid[i,j]))
                        if kind not in info or value[:3]<info[kind][:3]:
                            info[kind]=value
                    previous |= events
                chosen_cost = np.minimum(chosen_cost,fan[:,:,k-1])
                end,spent = nxt,paid
            for kind,events in (("seed",seed),("budget",budget)):
                register(kind,events,lambda i,j:text(info[kind][2:]))
            # Project every offered neighbor, including tied names, on the
            # same fixed n-1 labels. No solved full price enters its rank.
            partial_best = partial==partial.min(axis=1,keepdims=True)
            for kind,overlap in panel.overlap.items():
                values = (partial_best@overlap)[:,panel.fan]
                maximum = values==values.max(axis=2,keepdims=True)
                bad = ((price>best[:,None]) & (after==best[:,None]) &
                       (partial_best.sum(axis=1,keepdims=True)>1) &
                       (~maximum | (fan>=price[:,:,None])).all(axis=2))
                register(kind,bad,lambda i,j:text([partial_best[i].sum(),*values[i,j]]))
            direct = fees[a,price,0]
            certify = optimal & (price>width) & (strict[:,None]<direct)
            register("certify",certify,lambda i,j:text([strict[i],direct[i,j],strict[i]+direct[i,j]]))
            quoted = np.minimum(price,fan[:,:,0])
            alone = n+fees[a,quoted,0]
            covered = fees[a,price,1]
            both = n+fees[a,quoted,1]
            good = (quoted<price) & (both<alone) & (both<covered) & (both<direct)
            register("synergy",good,lambda i,j:text([quoted[i,j],direct[i,j],alone[i,j],covered[i,j],both[i,j]]))
            print(n,width,len(price),nt,*(z[-2] for z in census[-6:]),flush=True)
    table(root/"u35-census.tsv","test n width alignments starts cases affected failures bill_sha256",census)
    table(root/"u35-first.tsv","test n width masks ua tips start initial optimum winners details",first)


if __name__=="__main__":
    p=ArgumentParser(description=__doc__)
    p.add_argument("folder",type=Path)
    run(p.parse_args().folder)
