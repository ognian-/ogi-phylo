"""Minimum additional questions covering every unit of distance shortfall."""
from pathlib import Path
from collections import defaultdict,Counter
from itertools import combinations
import json
import sys
import numpy as np
from u37_probes import BASE,FOREST,LEAVES,demands
from optimal import check


def columns(rows,paid):
    banned=set(paid)
    clades=Counter()
    for i,(_,j,t,_)in enumerate(rows):
        for v in t^FOREST[j]:
            if v not in banned:
                clades[v]|=1<<i
    for v in sorted(clades):
        yield v,clades[v]
    # A rooted triple ab|c holds iff the MRCA depth of ab is greater
    # than that of ac. Equal depths include bc|a, never ab|c.
    names=[(a,b,c)for a,b in combinations(range(len(LEAVES)),2)for c in range(len(LEAVES))
           if c!=a and c!=b and (LEAVES[a],LEAVES[b],LEAVES[c]) not in banned]
    a,b,c=np.array(names,dtype=np.int16).T
    def profile(T):
        F=np.array([[bool(x&u)for u in T] for x in LEAVES],dtype=np.int16)
        G=F@F.T
        return np.packbits(G[a,b]>G[a,c])
    bank=[profile(t)for t in FOREST]
    matrix=np.vstack([profile(t)^bank[j] for _,j,t,_ in rows])
    for offset in range(0,matrix.shape[1],4096):
        chunk=np.unpackbits(matrix[:,offset:offset+4096],axis=1)
        packed=np.packbits(chunk,axis=0,bitorder='little').T.copy()
        for i,col in enumerate(packed):
            j=8*offset+i
            if j<len(names):
                yield tuple(LEAVES[k]for k in names[j]),int.from_bytes(col,'little')


def compress(rows,paid):
    types=defaultdict(list)
    classes=Counter()
    n=max(r[-1]for r in rows)
    for q,r in columns(rows,paid):
        classes['clade' if type(q)==int else 'triple']+=1
        if r:
            classes['positive']+=1
            if len(types[r])<n:
                types[r].append(q)
    classes['patterns']=len(types)
    return types,classes


def bits(value):
    while value:
        b=value&-value
        yield b.bit_length()-1
        value^=b


def minimum(rows,types):
    questions=[q for v in types.values()for q in v]
    cols=[m for m,v in types.items()for q in v]
    # At most max(deficit) copies of an equal column are useful.
    full=(1<<len(rows))-1
    extra=sum(1<<j for j,r in enumerate(rows)if r[-1]==2)
    check(all(0<r[-1]<=2 for r in rows),'nonbinary demands')
    lists=[[]for _ in rows]
    for i,m in enumerate(cols):
        for j in bits(m):
            lists[j].append(i)
    order=sorted(range(len(rows)),key=lambda i:(-rows[i][-1],len(lists[i]),i))
    masks=[sum(1<<k for k in v)for v in lists]
    def search(need,twice,forbid,budget):
        log['calls']+=1
        if not need:
            return []
        union=0
        lower=0
        pivot=None
        for i in order:
            if need>>i&1:
                if pivot is None:
                    pivot=i
                choices=masks[i]&~forbid
                n=1+(twice>>i&1)
                if choices.bit_count()<n:
                    log['empty']+=1
                    return
                if not union&choices:
                    lower+=n
                    union|=choices
                    if lower>budget:
                        log['packing']+=1
                        return
        if budget==1:
            for j in lists[pivot]:
                if not forbid>>j&1 and need&cols[j]==need:
                    return [questions[j]]
            return
        # If a solution contains i but not a dominating j, exchange them.
        # If it contains both, the branch selecting j first can still take i.
        candidates=sorted(bits(masks[pivot]&~forbid),key=lambda j:-(cols[j]&need).bit_count())
        kept=[]
        for j in candidates:
            z=cols[j]&need
            if any(z&~v==0 for v in kept):
                log['dominated']+=1
                continue
            kept.append(z)
            answer=search((need&~z)|twice,twice&~z,forbid|(1<<j),budget-1)
            if answer is not None:
                return [questions[j]]+answer
    proof=[]
    for budget in range(1,len(rows)*2+1):
        log=Counter()
        chosen=search(full,extra,0,budget)
        proof.append(dict(k=budget,found=int(chosen is not None),**{s:log[s]for s in
                       ('calls','empty','packing','dominated')}))
        if chosen is not None:
            check(len(chosen)==len(set(chosen))==budget,'incorrect cardinality')
            return chosen,proof
    raise ValueError('infeasible calibration')


def fit(src,dest,verify):
    from u36_probes import direct
    from hashlib import sha256
    from u37_probes import HERE
    rows=demands(src)
    types,stat=compress(rows,BASE)
    added,proof=minimum(rows,types)
    for i,j,t,d in rows:
        check((direct(t,added)^direct(FOREST[j],added)).bit_count()>=d,'unrepaired comparison')
    rec=dict(protocol=sha256((HERE/'u37_probes_protocol.txt').read_bytes()).hexdigest(),
             calibration=sha256(src.read_bytes()).hexdigest(),deficits=len(rows),
             units=sum(r[-1]for r in rows),**stat,proof=proof,added=added)
    text=json.dumps(rec,indent=2)+'\n'
    if verify:
        check(dest.read_text()==text,'different frozen repair')
    else:
        dest.write_text(text)
    print('staged',len(BASE),len(added),proof,flush=True)


if __name__=='__main__':
    fit(Path(sys.argv[1]),Path(sys.argv[2]),'--verify' in sys.argv)
