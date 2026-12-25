"""Exact three- and four-rule agreement, including nonadjacent choices."""
from collections import Counter
from functools import reduce
from hashlib import sha256
from itertools import product,combinations
from math import comb
from operator import and_
from pathlib import Path
import random
import sys
from optimal import check
from s32_separator_cases import data
from s32_separators import Compiler
from s34_separator_min import fitch,schedules
from s35_separator_census import locks,queries
from s36_separator_trials import intersections
from s36_adjacent import accessible,resolve
from s37_hierarchy import Hierarchy
from t29_live_open import save


def bits(x):
    while x:
        b=x&-x
        yield b.bit_length()-1
        x^=b


def census(z,idx,lock,trees,plans,possible,first):
    n=z.n
    cond=locks(z,lock)
    names=[n0 for n0 in trees if cond['present']<=set(n0) and not cond['absent'].intersection(n0)]
    allnames=(1<<len(names))-1
    hit={1<<j:allnames for j in range(n)}
    for j,key in enumerate(names):
        b=1<<j
        for x in key:
            hit[x]=hit.get(x,0)|b
    rules=[(a,b,u) for a,b,u in queries(hit) if hit[a]&hit[b]&hit[u]]
    namesets=[hit[a]&hit[b]&hit[u]for a,b,u in rules]
    active=sum(1<<j for j,(s,_,_) in enumerate(plans) if all(
        (e not in cond['present'] or v>=0) and (e not in cond['absent'] or v<0)
        for e,v in zip(z.edge[1:],s,strict=True)))
    for x in hit:
        if x not in possible:
            possible[x]=sum(1<<j for j,(_,_,v) in enumerate(plans) if accessible(v,x))
    possible_rules=[active&possible[x]&possible[y]&possible[u] for x,y,u in rules]
    check(active and z.joint((),**cond)[0]==len(names),'empty joint')
    check(sum(v.bit_count() for v in namesets)==len(names)*(n-1),'single-rule mass')
    links=[sum(1<<j for j in range(i+1,len(rules)) if h&namesets[j]) for i,h in enumerate(namesets)]
    bins={k:Counter() for k in (3,4)}
    stamps={k:sha256() for k in (3,4)}

    def issue(group,support,assign):
        k=len(group)
        count=support.bit_count()
        check(bool(count)==bool(assign),'plan test failed')
        c=bins[k]
        if count:
            event='positive'
        elif k==3 or all(reduce(and_,(namesets[i]for i in g))for g in combinations(group,3)):
            event='minimal'
        else:
            event='shorter'
        c[event]+=1
        c['occurrences']+=count
        stamps[k].update(('%s/%d\n'%(group,count)).encode())
        if n>6 and c[event]>2 and c[event]%997:
            return
        masks=tuple(sorted({x for i in group for x in rules[i]}))
        actual,cost=z.joint(masks,**cond)
        check(actual==count,f'signed disagree {z.rows} {lock} {masks} {actual} {count}')
        c['checks']+=1
        c['visits']+=cost
        naive=sum(resolve(n,(*masks,*plans[j][2])) for j in bits(assign))
        check(naive>=count,'lost assignments')
        c['duplicates']+=naive>count
        for tag in [event]+(['overcount'] if naive>count else []):
            if (k,tag) not in first:
                profile=[reduce(and_,(namesets[i]for i in g)).bit_count()for g in combinations(group,k-1)]
                first[k,tag]=dict(k=k,event=tag,n=n,rows='/'.join(z.rows),lock=lock or '.',
                    rules=','.join('%x/%x'%rules[i][:2]for i in group),size=len(names),
                    deletions=','.join(map(str,profile)),joint=count,plans=assign.bit_count(),naive=naive)

    for i,neighbors in enumerate(links):
        for j in bits(neighbors):
            reach=neighbors&links[j]
            two=namesets[i]&namesets[j]
            may=possible_rules[i]&possible_rules[j]
            for a in bits(reach):
                three=two&namesets[a]
                seen=may&possible_rules[a]
                issue((i,j,a),three,seen)
                for b in bits(reach&links[a]):
                    issue((i,j,a,b),three&namesets[b],seen&possible_rules[b])
    for k,c in bins.items():
        check(c['occurrences']==len(names)*comb(n-1,k),'missing joint assignments')
        yield dict(n=n,idx=idx,lock=lock or '.',k=k,names=len(names),assignments=active.bit_count(),
            rules=len(rules),**{field:c[field]for field in ('positive','minimal','shorter','occurrences',
            'checks','visits','duplicates')},stamp=stamps[k].hexdigest())


def literal(dest):
    tests,first=[],{}
    for n in range(4,9):
        panels=[Hierarchy(data(parents,extras=extra)) for parents,extra in schedules(n)]
        for idx,(z,trees) in enumerate(zip(panels,fitch(n,panels),strict=True)):
            plans=list(z.witnesses())
            possible={}
            for symbols in product('-?+',repeat=len(z.marks)):
                tests.extend(census(z,idx,''.join(symbols),trees,plans,possible,first))
        print('physical',n,len(tests),list(first),flush=True)
        save(dest/'s37-hierarchy.tsv',tests)
        save(dest/'s37-agreement.tsv',list(first.values()))
    z=Hierarchy('AAA CAA AAA CCA ACA CAC AAC'.split())
    check(z.joint((3,5))[0]==0 and z.joint((5,8,13,16,29))[0]==0,'negative control')
    check(z.joint((3,))[0]==z.joint((3,3))[0]==z.joint((1,3,8))[0]==3,'duplicate demand')
    for bad in (0,-1,z.ua):
        try:
            z.joint((bad,))
        except ValueError:
            continue
        raise AssertionError('malformed mask')
    check(all((k,key)in first for k in (3,4)for key in ('minimal','overcount')),'missing obstruction')


def sample(g,cond,rng):
    cache=Counter()
    for i in g.used:
        m=g.mask[i]
        if m in cond['absent'] or any(m&k not in (0,m,k) for k in cond['present']):
            continue
        if not g.kinds[i]:
            cache[i]=1
        elif g.kinds[i]==2:
            cache[i]=sum(cache[j] for j in g.arcs[i])
        else:
            a,b=g.arcs[i]
            cache[i]=cache[a]*cache[b]
    def pick(i):
        if not g.kinds[i]:
            return
        if g.kinds[i]==2:
            j=rng.randrange(cache[i])
            for a in g.arcs[i]:
                if j<cache[a]:
                    yield from pick(a)
                    return
                j-=cache[a]
            raise ValueError('incomplete alternatives')
        a,b=g.arcs[i]
        yield tuple(sorted((g.mask[a],g.mask[b])))
        yield from pick(a)
        yield from pick(b)
    return cache[g.root],lambda:list(pick(g.root))


def large(dest):
    result=[]
    rng=random.Random(3701)
    for m in (5,6):
        for shape,parents in [('path',tuple(range(m-1))),('binary',tuple((j-1)//2 for j in range(1,m)))]:
            z=Hierarchy(data(parents))
            g=Compiler(z.rows).graph
            for lock in ('?'*(m-1),'+'*(m-1),'-'*(m-1),'+-?+-'[:m-1]):
                cond=locks(z,lock)
                count,rules,_=intersections(g,**cond)
                size,select=sample(g,cond,rng)
                check(size==count==z.joint((),**cond)[0],'grammar total')
                for k in (3,4,5):
                    c=Counter()
                    stamp=sha256()
                    for i in range(24):
                        chosen=rng.sample(select(),k)
                        if i%2:
                            chosen[-1]=rng.choice(sorted(rules))
                        demand=tuple(sorted({v for a,b in chosen for v in (a,b,a|b)}))
                        truth=g.conditional(set(demand)|cond['present'],cond['absent'])
                        got,cost=z.joint(demand,**cond)
                        check(got==truth and (truth or i%2),'hierarchy mismatch')
                        c['positive']+=bool(got)
                        c['zero']+=not got
                        c['work']+=cost
                        c['peak']=max(c['peak'],cost)
                        stamp.update(('%s/%d\n'%(demand,got)).encode())
                    result.append(dict(n=z.n,shape=shape,lock=lock,k=k,size=size,rules=len(rules),
                        states=len(g.used),**{s:c[s]for s in ('positive','zero','work','peak')},
                        stamp=stamp.hexdigest()))
                print('grammar',shape,m,lock,len(g.used),flush=True)
    save(dest/'s37-hierarchy-grammar.tsv',result)


if __name__=='__main__':
    dest=Path(sys.argv[1])
    dest.mkdir(exist_ok=True,parents=True)
    for mode in sys.argv[2:] or ['literal','large']:
        {'literal':literal,'large':large}[mode](dest)
