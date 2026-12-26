"""Price all four-column informative binary projections on d2, d6 and d10."""
from collections import Counter
from hashlib import sha256
from itertools import combinations
from math import comb
from pathlib import Path
import json
import subprocess as sp
import sys
from optimal import check
from independent import replay
from s38_floors import bits, cube
from u30_run import rows
from t29_live_open import save


def alignment(root,raw,name):
    suite='public'if name=='d10'else 'validation'
    source=root/f'larch3-r21.e5SIe8JE/candidate/panels/{suite}/cold/{name}/solution/witness.pb'
    cert=json.loads((raw/f'cold-{name}.json').read_text())
    graph=replay.native(source)
    obs,_,_,score,_=replay.parse_tree(graph,literal=True)
    identity=replay.bound['reference_and_observations_pin'](obs,graph.reference,graph.reference_id)
    check(identity==(cert['reference_sha256'],cert['observations_sha256'])and
          sha256(source.read_bytes()).hexdigest()==cert['source_sha256'] and
          score==cert['upper_bound'],'different alignment')
    states=[1<<b'ACGT'.index(t)for t in graph.reference.upper()]
    columns={}
    for i,leaf in enumerate(sorted(obs),1):
        for pos,mask in obs[leaf]:
            columns.setdefault(pos,bytearray([states[pos-1]])*(len(obs)+1))[i]=mask
    variable={i:c for i,c in columns.items()if len(set(c))==2 and set(c)<={1,2,4,8}}
    eligible={i:''.join('01'[v!=c[0]]for v in c)for i,c in sorted(variable.items())
              if min(Counter(c).values())>=2}
    return len(obs),len(variable),eligible


def projected(w,indices):
    return sum(1<<v for v in {sum((x>>i&1)<<j for j,i in enumerate(indices))for x in bits(w)})


def classify(w,bank):
    # Minimize integer site charges consistent with every proper restriction
    # and the distinct-row bound on the full support. No common topology
    # is assumed in this relaxation.
    show,full,held,keep=bank[4][w]
    lower=max(w.bit_count()-1,8-show)
    pair=[(i,j,bank[2][projected(w,(i,j))][1])for i,j in combinations(range(4),2)]
    triple=[bank[3][projected(w,tuple(j for j in range(4)if j!=i))][1] for i in range(4)]
    def possible(total):
        for a,b,c in combinations(range(1,total),3):
            prices=a,b-a,c-b,total-c
            if (all(total-prices[i]>=v for i,v in enumerate(triple)) and
                all(prices[i]+prices[j]>=p for i,j,p in pair)):
                return prices
    tight=next(x for x in range(lower,full+1) if possible(x))
    return show,keep,lower,tight,full,held,','.join(map(str,possible(tight)))


def run(root,raw,mode,tool=None):
    check(mode in ('read','run','check')and (mode=='read')==(tool is None),'site mode')
    bank={k:cube(k,[],Counter())for k in (2,3,4)}
    memo={w:classify(w,bank) for w in bank[4]}
    allsets=Counter((full-tight,held-full)for _,_,_,tight,full,held,_ in memo.values())
    cone=[dict(price_gain=g,forced_loss=v,supports=c)for (g,v),c in sorted(allsets.items())]
    check(sum(allsets.values())==32297,'site census')
    totals=[]
    details=[]
    examples=[]
    for name in ('d2','d6','d10'):
        n,b,columns=alignment(root,raw,name)
        m=len(columns)
        print(name,n,b,m,comb(m,4),flush=True)
        path=raw/f'{name}-binary.tsv'
        if tool:
            data=f'{n+1} {m}\n'+''.join(f'{i} {v}\n'for i,v in columns.items())
            result=sp.run([tool],input=data,text=True,stdout=sp.PIPE,check=True)
            if mode=='run':path.write_text(result.stdout)
            else:check(path.read_text()==result.stdout,'different word census')
        bins=Counter()
        first={}
        seen=set()
        for r in rows(path):
            w=int(r['support'])
            amount=int(r['cases'])
            sites=tuple(int(r[x])for x in 'abcd')
            physical=set(zip(*(columns[i]for i in sites),strict=True))
            rebuilt=sum(1<<int(''.join(reversed(t)),2)for t in physical)
            check(w==rebuilt and amount>0 and tuple(sorted(set(sites)))==sites and w not in seen,
                  'different physical support')
            seen.add(w)
            show,keep,lower,tight,full,held,vector=memo[w]
            key=show,keep,lower,tight,full,held
            bins[key]+=amount
            first.setdefault(key,dict(case=name,support=w,sites=','.join(map(str,sites)),display=show,
                                      at_optimum=keep,base=lower,relaxed=tight,price=full,forced=held,allocation=vector))
        check(sum(bins.values())==comb(m,4),'incomplete physical quartet counts')
        total=Counter()
        for key,z in sorted(bins.items()):
            show,keep,lower,tight,full,held=key
            total.update(strict=z*(held>full),two=z*(held>=full+2),above_base=z*(full>lower),
                         above_proper=z*(full>tight),both=z*(full>tight and held>full))
            details.append(dict(case=name,display=show,at_optimum=keep,base=lower,relaxed=tight,
                                price=full,forced=held,quartets=z))
            examples.append(first[key])
        totals.append(dict(case=name,tips=n,binary=b,eligible=m,patterns=len(set(columns.values())),
                           quartets=comb(m,4),supports=len(seen),**total))
    for label,seq in [('cone',cone),('groups',details),('examples',examples),('results',totals)]:
        path=raw/f's38-sites-{label}.tsv'
        if mode=='run':save(path,seq)
        else:
            check(rows(path)==[{k:str(v)for k,v in r.items()}for r in seq],'different '+label)
    print(totals,flush=True)


if __name__=='__main__':
    run(Path(sys.argv[1]),Path(sys.argv[2]),*sys.argv[3:])
