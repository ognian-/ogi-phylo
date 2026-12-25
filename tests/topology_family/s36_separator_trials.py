"""Literal adjacency census and independent sum/product inside-outside counts."""
from collections import Counter,defaultdict
from hashlib import sha256
from itertools import product,combinations
from pathlib import Path
import sys
from optimal import check
from s32_separator_cases import data
from s32_separators import Compiler
from s34_separator_min import fitch,schedules
from s35_separator_census import locks,queries
from s36_adjacent import Adjacent,accessible,resolve
from t29_live_open import save


def pairs(rules):
    inner = defaultdict(list)
    for a,b in sorted(rules):
        inner[a|b].append((a,b))
    for x,y in sorted(rules):
        for u,c in ((x,y),(y,x)):
            for a,b in inner[u]:
                yield a,b,c


def literal(dest):
    tests,first = [],{}
    for n in range(3,9):
        panels = [Adjacent(data(parents,extras=extra)) for parents,extra in schedules(n)]
        for idx,(z,trees) in enumerate(zip(panels,fitch(n,panels),strict=True)):
            all_plans = list(z.witnesses())
            possible = {}
            for symbols in product('-?+',repeat=len(z.marks)):
                cond = locks(z,symbols)
                lock = ''.join(symbols) or '.'
                names = [name for name in trees if cond['present']<=set(name) and
                         not cond['absent'].intersection(name)]
                hit = {1<<j:(1<<len(names))-1 for j in range(n)}
                for i,t in enumerate(names):
                    for x in t:
                        hit[x] = hit.get(x,0)|1<<i
                rules = [(a,b) for a,b,u in queries(hit) if hit[a]&hit[b]&hit[u]]
                active = sum(1<<j for j,(s,_,_) in enumerate(all_plans)
                        if all((e not in cond['present'] or v>=0) and (e not in cond['absent'] or v<0)
                               for e,v in zip(z.edge[1:],s,strict=True)))
                for x in hit:
                    if x not in possible:
                        possible[x] = sum(1<<j for j,(_,_,v) in enumerate(all_plans) if accessible(v,x))
                check(active and z.together(1,2,4,needs=(),**cond)[0]==len(names),'unconditioned count')
                stamp = sha256()
                tally = Counter()
                for a,b,c in pairs(rules):
                    u,v = a|b,a|b|c
                    t = a,b,u,c,v
                    count = (hit[a]&hit[b]&hit[u]&hit[c]&hit[v]).bit_count()
                    plans = active&possible[a]&possible[b]&possible[c]&possible[u]&possible[v]
                    check(bool(plans)==bool(count),'inconsistent common resolution')
                    pos = all(hit[i]&hit[j] for i,j in combinations(t,2))
                    event = 'admitted' if count else 'pairwise' if pos else 'disjoint'
                    tally[event] += 1
                    tally['occurrences'] += count
                    stamp.update(f'{a:x}/{b:x}/{c:x}/{count}\\n'.encode())
                    if n<=6 or tally[event]<=2 or tally[event]%251==0:
                        actual,cost = z.together(a,b,c,**cond)
                        check(count==actual,'joint count failed')
                        tally['signed'] += 1
                        tally['visits'] += cost
                        naive = sum(resolve(n,(*t,*v0)) for j,(_,_,v0) in enumerate(all_plans) if plans>>j&1)
                        check(naive>=count,'lost positive assignments')
                        tally['overcount'] += int(naive>count)
                        for tag in [event]+(['overcount'] if naive>count else []):
                            if tag not in first:
                                first[tag] = dict(event=tag,n=n,rows='/'.join(z.rows),lock=lock,
                                        a=hex(a),b=hex(b),c=hex(c),trees=len(names),
                                        inner=(hit[a]&hit[b]&hit[u]).bit_count(),
                                        outer=(hit[u]&hit[c]&hit[v]).bit_count(),joint=count,
                                        plans=plans.bit_count(),naive=naive)
                check(tally['occurrences']==len(names)*(n-2),'missing adjacency')
                tests.append(dict(n=n,idx=idx,lock=lock,names=len(names),plans=active.bit_count(),
                    rules=len(rules),**{k:tally[k]for k in ('admitted','pairwise','disjoint','occurrences',
                    'signed','visits','overcount')},stamp=stamp.hexdigest()))
        print('physical',n,len(tests),flush=True)
    z = Adjacent('AAA CAA AAA CCA ACA CAC AAC'.split())
    check([z.together(5,8,16,needs=v)[0]for v in [(),(1,3),(1,8),(3,8),(1,2,3,4,8)]]
          ==[102,3,3,3,0],'six-tip control')
    check('pairwise' in first and 'overcount' in first,'missing obstruction')
    save(dest/'s36-boundary.tsv',list(first.values()))
    save(dest/'s36-adjacent.tsv',tests)


def intersections(g,present,absent):
    """Use only the grammar's disjoint sums and independent products."""
    count = Counter()
    heads = defaultdict(Counter)
    for z in g.used:
        m = g.mask[z]
        if m in absent or any(x&m and x&~m and m&~x for x in present):
            continue
        if not g.kinds[z]:
            count[z] = 1
        elif g.kinds[z]==2:
            for x in g.arcs[z]:
                count[z] += count[x]
                heads[z].update(heads[x])
        else:
            x,y = g.arcs[z]
            count[z] = count[x]*count[y]
            if count[z]:
                heads[z][tuple(sorted((g.mask[x],g.mask[y])))] = count[z]
    outside = Counter({g.root:1})
    rules,joined = Counter(),Counter()
    for z in reversed(g.used):
        if not outside[z] or not count[z]:
            continue
        if g.kinds[z]==2:
            for x in g.arcs[z]:
                outside[x] += outside[z]
        elif g.kinds[z]:
            x,y = g.arcs[z]
            rules[tuple(sorted((g.mask[x],g.mask[y])))] += outside[z]*count[z]
            for i,j in ((x,y),(y,x)):
                context = outside[z]*count[j]
                outside[i] += context
                for (a,b),c in heads[i].items():
                    joined[a,b,g.mask[j]] += context*c
    size = count[g.root]
    n = g.mask[g.root].bit_count()
    check(sum(rules.values())==size*(n-1) and sum(joined.values())==size*(n-2),'grammar mass')
    return size,rules,joined


def large(dest):
    results = []
    for m in (5,6):
        for shape,parents in [('path',tuple(range(m-1))),('binary',tuple((j-1)//2 for j in range(1,m)))]:
            z = Adjacent(data(parents))
            g = Compiler(z.rows).graph
            for lock in ('?'*(m-1),'+'*(m-1),'-'*(m-1),'+-?+-'[:m-1]):
                cond = locks(z,lock)
                size,rules,joint = intersections(g,**cond)
                counts = Counter()
                for a,b,c in pairs(rules):
                    n = joint[a,b,c]
                    counts[bool(n)] += 1
                    if counts[bool(n)]<=30 or counts[bool(n)]%211==0:
                        v,cost = z.together(a,b,c,**cond)
                        check(v==n,'grammar mismatch')
                        counts['signed'] += 1
                        counts['work'] += cost
                check(counts[True]==len(joint),'missed combination')
                results.append(dict(n=z.n,shape=shape,lock=lock,count=size,rules=len(rules),joined=len(joint),
                               absent=counts[False],checks=counts['signed'],visits=counts['work']))
            print('grammar',shape,m,len(g.used),flush=True)
    save(dest/'s36-adjacent-grammar.tsv',results)


if __name__=='__main__':
    dest = Path(sys.argv[1])
    dest.mkdir(exist_ok=True,parents=True)
    for job in sys.argv[2:] or ['literal','large']:
        {'literal':literal,'large':large}[job](dest)
