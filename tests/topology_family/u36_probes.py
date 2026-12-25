"""Recheck both Strassen price certificates and score physical edit holdouts."""
from collections import Counter
from itertools import combinations
from pathlib import Path
import json
import sys
from optimal import check
from t29_live_open import save

HERE = Path(__file__).resolve().parent
X = json.loads((HERE/'u36_probes.json').read_text())
FOREST = tuple(frozenset(r) for r in X['trees'])
MASK = max(FOREST[0])
LEAVES = [1<<j for j in range(MASK.bit_length()) if MASK>>j&1]
ORIGINAL,SWAP,STAGED,JOINT = [[tuple(t) if type(t)==list else t for t in X[k]]
                              for k in ('original','swap','staged','joint')]
BANK = list(dict.fromkeys(ORIGINAL+SWAP+STAGED+JOINT))
FIELDS = ('original','swap','staged','joint')
PHASES = ('swap','nni','regraft','cherry','gather')


def encode():
    def mask(x):
        m = sum(1<<j for j,v in enumerate(LEAVES) if v&x)
        check(x&~MASK==0,'unknown name')
        print(m&((1<<64)-1),m>>64)
    print(len(BANK))
    for q in BANK:
        qs = (q,) if type(q)==int else q
        print(len(qs))
        for t in qs:
            mask(t)
    for k,t in zip((26,32,34,33),([],SWAP,SWAP+STAGED,JOINT),strict=True):
        check(len(set(ORIGINAL+t))==k,'duplicate question')
        print(sum(1<<BANK.index(z) for z in ORIGINAL+t))
    for t in FOREST:
        for x in sorted(t):
            mask(x)


def direct(T,bank):
    def bit(q):
        if type(q)==int:
            return q in T
        a,b,c = q
        return any(a&t and b&t and not c&t for t in T)
    return sum(int(bit(q))<<i for i,q in enumerate(bank))


def edit(T,kind,e):
    a,b = e[:2]
    if kind==0:
        return frozenset(t^(a|b) if bool(t&a)!=bool(t&b) else t for t in T)
    if kind==1:
        return T-{a}|{e[-1]}
    check(kind==2,'unregistered edit')
    base = {w&~a for w in T if (w&~a).bit_count()>1}
    check(b in base or b in LEAVES,'unreachable residual edge')
    return frozenset({b|a}|{w|a if w!=b and w&b==b else w for w in base})


def certify():
    import numpy as np
    # Distinct candidate rooted triples and clades. A never-observed
    # clade has zero load, so only symmetric differences are needed.
    Xs = [(a,b,c) for a,b in combinations(range(len(LEAVES)),2)
          for c in range(len(LEAVES)) if c not in (a,b)
          and (LEAVES[a],LEAVES[b],LEAVES[c]) not in ORIGINAL]
    a,b,c = np.asarray(Xs,dtype=np.int16).T
    def profile(T):
        F = np.asarray([[int(bool(w&v))for w in T] for v in LEAVES],dtype=np.int16)
        G = F@F.T
        return G[a,b]>G[a,c]
    for name in ('swap_dual','dual'):
        price = Counter()
        weights = np.zeros(len(a),dtype=np.int64)
        total = 0
        for row,w in X[name]:
            if name=='dual':
                kind,i,e,j,deficit = row
            else:
                (i,*e),j,deficit = row
                kind = 0
            t,s = edit(FOREST[i],kind,e),FOREST[j]
            check(w>0 and i!=j and t not in FOREST and
                  deficit==3-(direct(t,ORIGINAL)^direct(s,ORIGINAL)).bit_count(),'wrong demand')
            total += w*deficit
            for z in t^s:
                if z not in ORIGINAL:
                    price[z] += w
            weights += w*(profile(t)^profile(s))
        cap = int(max(max(price.values()),weights.max()))
        expected = 7 if name=='dual' else 6
        check((total+cap-1)//cap==expected and (expected==6 or (total,cap)==(37,6)),'dual failed')
        print(name,total,cap,expected)


def report(src,dest):
    certify()
    rows,summary = [],[]
    totals,misses,base = Counter(),Counter(),[]
    prev = 0
    for line in src.read_text().splitlines():
        tag,*values = line.split()
        p,*tail = map(int,values)
        if tag=='base':
            check(p==len(base) and tail==[direct(FOREST[p],BANK)],'original probe mismatch')
            base.extend(tail)
        elif tag=='sample':
            i,bits,*tree = tail
            it = iter(tree)
            found = set()
            def visit():
                j = next(it)
                if j:
                    return LEAVES[j-1]
                a,b = visit(),visit()
                check(not a&b and a&-a<b&-b,'noncanonical name')
                found.add(a|b)
                return a|b
            check(visit()==MASK and next(it,None) is None and len(found)==94 and
                  direct(found,BANK)==bits and found not in FOREST,'sample reading')
        elif tag=='stage':
            skipped,hits,old,n = tail
            summary.append(dict(edit=PHASES[p-1],excluded=skipped,overlap=hits,old_names=old,
                                new_names=n-prev,total=n))
            prev = n
        else:
            check(tag=='bin','bad probe record')
            mode,*dist,n = tail
            totals[p,mode] += n
            for j,d in enumerate(dist):
                if d<3:
                    misses[p,mode,j] += n
            rows.append(dict(edit=PHASES[p-1],frame=('raw','unique','novel')[mode],
                             **dict(zip(FIELDS,dist,strict=True)),count=n))
    check(len(base)==len(summary)==5,'missing phases')
    for p,r in enumerate(summary,1):
        a,b,c = (totals[p,j] for j in range(3))
        check(b-c==r['old_names'] and c==r['new_names'] and a>=b,'bad deduplication')
        r.update(raw=a,unique=b,duplicate=a-b)
        for j,k in enumerate(FIELDS):
            for h,scope in enumerate(('raw','unique','novel')):
                r[k+'_'+scope] = misses[p,h,j]
    check(totals[1,0]==22220 and totals[2,0]==930 and summary[1]['overlap']==272 and
          misses[3,0,1]==82 and not any(misses[i,0,j] for i in (1,2,3) for j in (2,3)),
          'changed calibration edits')
    check(sum(v['raw']+v['excluded'] for v in summary[3:])==5*4465*185,'incomplete two-leaf census')
    save(dest/'u36-probes.tsv',summary)
    save(dest/'u36-distance.tsv',rows)


if __name__=='__main__':
    if len(sys.argv)==1:
        encode()
    else:
        report(*map(Path,sys.argv[1:]))
