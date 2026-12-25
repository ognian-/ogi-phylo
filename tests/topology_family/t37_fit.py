"""Minimum literal questions and parity codes on completed cohorts only."""
from collections import Counter,defaultdict
from functools import cache
from itertools import combinations
from pathlib import Path
import json
import sys
from optimal import check
from a15_founder_native import read
from c37_sources import A35,A36,PUB


def contrasts(src,controls):
    root=src/'live'
    rights={(r['group'],r['lane'],r['kind'],int(r['bit'],16)):r['production']
            for r in read(root/'rights.tsv')}
    def names(r):
        out=set()
        for kind,name in (('optional','held'),('inherited','inherited')):
            rest=int(r[name],16)
            while rest:
                bit=rest&-rest
                out.add((kind,rights[r['group'],r['lane'],kind,bit]))
                rest-=bit
        check(len(out)==int(r['pending']),'payment labels')
        return frozenset(out)
    states={(r['trial'],r['stage'],r['ordinal']):r for r in read(root/'states.tsv')}
    for z in read(controls):
        k=z['trial']
        left,right=[states[k,'purchase',z[tag]]for tag in ('left','right')]
        a,b=[states[k,'grant3',z[tag]]for tag in ('left','right')]
        check(left['room']==right['room']==z['before'] and left['bank']==right['bank'] and
              left['grammar']==right['grammar'] and left['payment']!=right['payment'] and
              a['source']==b['source'] and a['room']==z['lower']and b['room']==z['higher'],
              'invalid contrast')
        delta=names(left)^names(right)
        check(delta,'unreadable contrast')
        yield delta,dict(count=z['left_count']!=z['right_count'],room=z['lower']!=z['higher'],all=True)


def minimal(edges):
    # Supersets cannot force additional questions.
    todo=[]
    for e in sorted(set(edges),key=lambda d:(len(d),sorted(d))):
        if not any(d<=e for d in todo):
            todo.append(e)
    @cache
    def solve(ids):
        if not ids:return ()
        i=ids[0]
        results=[]
        for q in sorted(todo[i]):
            rest=tuple(j for j in ids if q not in todo[j])
            results.append(tuple(sorted((q,*solve(rest)))))
        return min(results,key=lambda z:(len(z),z))
    # A packing of disjoint difference sets certifies optimality when tight.
    @cache
    def pack(ids):
        if not ids:return ()
        i=ids[0]
        take=(i,*pack(tuple(j for j in ids if not todo[i]&todo[j])))
        skip=pack(ids[1:])
        return take if len(take)>=len(skip)else skip
    ids=tuple(range(len(todo)))
    panel=solve(ids)
    witnesses=[todo[j] for j in pack(ids)]
    check(len(witnesses)<=len(panel) and all(not a&b for a,b in combinations(witnesses,2))
          and all(set(panel)&e for e in edges),'cover certificate')
    return panel,witnesses,solve.cache_info().currsize


def encode(edges,panel):
    tags={sum(1<<j for j,q in enumerate(panel)if q in d)for d in edges}
    check(0 not in tags,'missing question')
    # A nonzero b-bit column code separates a contrast when the XOR
    # of its incident codes is nonzero. Every minimal column is used alone
    # on some contrast. Close constraints as the last member is assigned.
    stops=defaultdict(list)
    for mask in sorted(tags):
        idx=[j for j in range(len(panel))if mask>>j&1]
        stops[idx[-1]].append(idx[:-1])
    check(all(1<<j in tags for j in range(len(panel))),'redundant column')
    visits=Counter()
    def assign(cols,b):
        i=len(cols)
        if i==len(panel):return cols
        forbidden=set()
        for prior in stops[i]:
            x=0
            for j in prior:x^=cols[j]
            forbidden.add(x)
        for code in range(1,1<<b):
            visits[b]+=1
            if code in forbidden:continue
            v=assign(cols+(code,),b)
            if v:return v
        return None
    for b in range(1,len(panel)+1):
        chosen=assign((),b)
        if chosen:
            masks=[sum(1<<j for j,c in enumerate(chosen)if c>>i&1)for i in range(b)]
            check(all(any((x&m).bit_count()%2 for m in masks)for x in tags),'code collision')
            return masks,[visits[k]for k in range(1,b+1)]


def fit(root,studies):
    samples=[]
    for i,tag in enumerate(studies,35):
        controls=PUB/f'A{i}-B{i}/u{i}-refill.tsv'
        samples.extend(contrasts(root/tag/'temporal',controls))
    result={}
    for target in ('count','room','all'):
        edges=[d for d,valid in samples if valid[target]]
        panel,witnesses,work=minimal(edges)
        codes,visits=encode(edges,panel)
        result[target]=dict(questions=panel,masks=codes,rows=len(edges),distinct=len(set(edges)),
            witnesses=[sorted(w) for w in witnesses],states=work,visits=visits)
        print(target,len(edges),len(panel),len(witnesses),len(codes),work,visits,flush=True)
    return json.dumps(result,indent=2)+'\n'


if __name__=='__main__':
    root,dest=map(Path,sys.argv[1:3])
    body=fit(root,(A35,A36,*sys.argv[3:]))
    if dest.exists():
        check(body==dest.read_text(),'training panel changed')
    else:
        dest.write_text(body)
