"""Small marginal-obstruction census, scored directly by batched Fitch.

One representative for each rooted shape and every distribution of the
remaining tips across bags and colors. All weak, strong and optional marker
domains are represented by absent, present and unlocked filters on unit
markers. Automorphisms may repeat a distribution, so these are test counts.
"""
from functools import cache
from hashlib import sha256
from itertools import product,combinations,combinations_with_replacement
from math import prod
from pathlib import Path
import sys
from tempfile import TemporaryDirectory

from optimal import check
from s32_separator_cases import Case,data
from s33_separator_panel import shapes
from s33_separator_clades import questions
from s34_separator_lab import Lab,Panel,options,parse_tree,tree_key
from s34_separator_small import census


def schedules(n):
    for m in range(1,1+n//2):
        for parents in shapes(m):
            for extra in combinations_with_replacement(product(range(m),"AC"),n-2*m):
                yield parents,extra


def fitch(n,models):
    # One six-bit integer lane per alignment and one state-mask pair per
    # column. Scores cannot reach 32 at n<=8, at most four binary columns.
    step=6
    one=sum(1<<(step*i) for i in range(len(models)))
    expected=sum(z.score<<(step*i) for i,z in enumerate(models))
    winners=[[] for z in models]
    width=max(len(z.rows[0]) for z in models)
    initial=[]
    for leaf in range(1,n+1):
        states=[]
        for j in range(width):
            y=sum(1<<(step*i) for i,z in enumerate(models) if z.rows[leaf][j:j+1]=="C")
            states.append((one^y,y))
        initial.append(tuple(states))

    @cache
    def saved(mask):
        return list(subsets(mask))

    def subsets(mask):
        if not mask&(mask-1):
            yield (),initial[mask.bit_length()-1],0
            return
        a=(mask-1)&mask
        while a:
            b=mask^a
            if a<b:
                for left,x,xc in saved(a):
                    for right,y,yc in saved(b):
                        score=xc+yc
                        states=[]
                        for (l,r),(p,q) in zip(x,y):
                            change=one^((l&p)|(r&q))
                            score+=change
                            states.append(((l&p)|(change&(l|p)),(r&q)|(change&(r|q))))
                        yield left+right+(mask,),states,score
            a=(a-1)&mask

    count=0
    for name,pairs,score in subsets((1<<n)-1):
        count+=1
        score+=sum(one^l for l,r in pairs)  # fixed UA is zero
        check(((score+(one<<5)-expected)&(one<<5))==one<<5,"cheaper physical tree")
        bad=score^expected
        flags=bad|(bad>>1)|(bad>>2)|(bad>>3)|(bad>>4)
        match=(~flags)&one
        while match:
            first=match&-match
            winners[(first.bit_length()-1)//step].append(tuple(sorted(name)))
            match-=first
    saved.cache_clear()
    check(count==prod(range(1,2*n-2,2)) and all(winners),"incomplete physical census")
    return winners


def probe(lab,z,code,test,names,support,shown,hidden):
    flags=options(show=shown,hide=hidden)
    with TemporaryDirectory() as work:
        path=Path(work)/"batch"
        path.write_text("".join(f"{a:x} {b:x}\n" for a,b in test))
        raw=lab.execute(z,code,["--batch",path,"--sample",*flags])
    for (a,b),line in zip(test,raw.decode().splitlines(),strict=True):
        x,y,c,n,t,h,g,w=line.split("\t")
        val=int(n)
        check((int(x,16),int(y,16),int(c),val)==(a,b,z.score,support[a,b]),"physical mismatch")
        if val:
            tree=parse_tree(w)
            check(tree in names,"no optimal witness")
            z.verify(tree,a,b,shown,hidden)
        else:
            check(w=="-","nonempty witness")
    return sha256(raw).hexdigest()


def run(lab):
    reports=[]
    first={}
    for n in range(2,9):
        choices=list(schedules(n))
        models=[]
        for i,(parents,extra) in enumerate(choices):
            name=f"mini-{n}-{i}"
            z=Panel(lab.out,lab.root,name,generated=Case(name,data(parents,extras=extra)))
            models.append(z)
        best=fitch(n,models)
        for z,(parents,extra),trees in zip(models,choices,best,strict=True):
            edges=sorted(z.marks)
            for pattern in product("-?+",repeat=len(edges)):
                shown={e for e,f in zip(edges,pattern) if f=="+"}
                hidden={e for e,f in zip(edges,pattern) if f=="-"}
                lock="".join(pattern) or "."
                names={t for t in trees if shown<=set(t) and not hidden.intersection(t)}
                check(names,"empty pattern")
                counts=census(z,names)
                pos={x for (x,y) in counts if not y}
                pairs={q for t in names for q in combinations(t,2)}
                test=[(a,b) for a,b in questions(n) if (not b or a in pos and b in pos and a|b in pos)]
                digest=probe(lab,z,lock,test,names,counts,shown,hidden)
                failures=[(a,b) for a,b in test if b and not counts[a,b]]
                inner=[(a,b) for a,b in failures if min(a.bit_count(),b.bit_count())>1]
                triple=[(a,b) for a,b in inner if (a,b) in pairs and (a,a|b) in pairs and (b,a|b) in pairs]
                single=len(hidden)==len(edges)
                check(not single or not failures,"one-component compatibility theorem")
                for event,candidates in (("marginal",failures),("two_internal",inner),
                        ("fixed_mixed",failures if shown and hidden and "?" not in lock else []),
                        ("pairwise",triple)):
                    if candidates and event not in first:
                        a,b=candidates[0]
                        first[event]=example(event,z,lock,names,counts,(a,b,a|b))
                if single and "opposite" not in first:
                    # Compatible clades in opposite signal components need
                    # not admit a common pivot, even in one missing piece.
                    internal=sorted(x for x in pos if x.bit_count()>1)
                    for a,b in combinations(internal,2):
                        if not a&b and (a,b) not in pairs and {a&z.sigma,b&z.sigma} in ({0,a},{0,b}):
                            first["opposite"]=example("opposite",z,lock,names,counts,(a,b))
                            break
                reports.append((z.name,n,len(edges)+1,",".join(map(str,parents)) or ".",
                                ",".join(f"{v}{c}" for v,c in extra) or ".",
                                tree_key(edges) or ".",lock,z.score,len(names),len(pos),
                                len(test)-(1<<n)+1,len(failures),len(inner),len(triple),digest))
        print("literal census",n,"tips",len(models),"models verified",flush=True)
    lab.publish("census","case tips bags parents extras markers lock score trees positive_clades "
                "candidate_rules missing_rules internal_missing pairwise_missing sha256",reports)
    lab.publish("minima","event case lock tips rows masks supports witnesses trees",first.values())


def example(event,z,lock,names,counts,features):
    proof=[]
    for m in features:
        t=min(t for t in names if m in t or m.bit_count()==1)
        z.verify(t)
        proof.append(tree_key(t))
    return (event,z.name,lock,z.n,",".join(z.rows),tree_key(features),
            ",".join(str(counts[m,0]) for m in features),";".join(proof),len(names))


if __name__=="__main__":
    out,root,tool=map(Path,sys.argv[1:])
    lab=Lab(tool,out,root,"census")
    run(lab)
    lab.done()
