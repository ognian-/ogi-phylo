"""Small physical census and a larger independent S32 grammar audit."""
from collections import Counter
from hashlib import sha256
from itertools import combinations, product
from pathlib import Path
import sys

from optimal import check
from s31_census import save
from s32_separator_cases import data
from s32_separators import Compiler
from u29_region import pair
from s33_separator_panel import shapes
from s34_separator_lab import table, tree_key
from s34_separator_min import fitch, schedules
from s35_separator_pair import Pair


def queries(pos):
    for u in sorted(pos):
        a = (u-1)&u
        while a:
            b = u^a
            if a<b and a in pos and b in pos:
                yield a,b,u
            a = (a-1)&u


def locks(z,pattern):
    edges = sorted(z.marks)
    return dict(present={e for e,f in zip(edges,pattern) if f=="+"},
                absent={e for e,f in zip(edges,pattern) if f=="-"})


def literal(dest):
    census = Path(__file__).resolve().parents[2]/"publication/A34-B34/s34-separator-census.tsv"
    prior = iter(table(census))
    tests = []
    first = {}
    def example(tag,triple,values):
        if tag in first:
            return
        masks = [p&q for p,q in combinations(values,2)]
        choices = [tree_key(names[(v&-v).bit_length()-1]) if v else "-" for v in masks]
        first[tag] = (tag,n,"/".join(z.rows),tree_key(sorted(z.marks)) or ".",lock,z.score,
                      len(names),tree_key(triple),*(m.bit_count() for m in masks),*choices)

    for n in range(2,9):
        panels = [Pair(data(parents,extras=extra)) for parents,extra in schedules(n)]
        for idx,(z,trees) in enumerate(zip(panels,fitch(n,panels),strict=True)):
            for symbols in product("-?+",repeat=len(z.marks)):
                lock = "".join(symbols) or "."
                cond = locks(z,symbols)
                ref = next(prior)
                names = [name for name in trees if cond["present"]<=set(name) and
                         not cond["absent"].intersection(name)]
                check(ref["case"]==f"mini-{n}-{idx}" and ref["lock"]==lock
                      and int(ref["trees"])==len(names),"wrong S34 census match")
                hit = {1<<j:(1<<len(names))-1 for j in range(n)}
                for i,t in enumerate(names):
                    bit = 1<<i
                    for x in t:
                        hit[x] = hit.get(x,0)|bit
                digest = sha256()
                tally = Counter()
                signed = translated = 0
                for a,b,u in queries(hit):
                    x,y,v = hit[a],hit[b],hit[u]
                    q = x&y&v
                    pairs = x&y,x&v,y&v
                    k = sum(map(bool,pairs))
                    tally[k] += 1
                    d = z.decide(a,b,**cond)
                    check(bool(q)==bool(d)==(k==3),"unsupported rule prediction")
                    translated += int(d.open_label>=0)
                    if q:
                        key = z.witness(a,b,**cond)
                        check(all(m in hit for m in key),"unattainable constructed clade")
                        bit = q
                        for m in key:
                            bit &= hit[m]
                        check(bit.bit_count()==1,"not an optimal physical witness")
                    elif k==2:
                        example("two_pairs",(a,b,u),(x,y,v))
                        if all(min(s.bit_count(),n+1-s.bit_count())>1 for s in (a,b,u)):
                            example("two_pairs_internal",(a,b,u),(x,y,v))
                        if "?" not in lock:
                            example("two_pairs_fixed",(a,b,u),(x,y,v))
                    values = tuple(t.bit_count() for t in (*pairs,q))
                    digest.update((f"{a:x}/{b:x}/"+",".join(map(str,values))+"\n").encode())
                    if n<=5 or tally[k]==1:
                        for bits,val in zip((3,5,6,7),values,strict=True):
                            check(z.support(a,b,bits,**cond)[0]==val,"signed mismatch")
                            signed += 1
                check(sum(tally.values())==int(ref["candidate_rules"]) and
                      sum(tally[i] for i in range(3))==int(ref["missing_rules"]),"S34 rule count")
                tests.append((n,idx,lock,len(names),sum(tally.values()),*(tally[i] for i in range(4)),
                              translated,signed,digest.hexdigest()))
                # Three arbitrary compatible clades need not describe one
                # vertex. Find the first failure at each scope by tip count.
                if "arbitrary" not in first or ("?" not in lock and "arbitrary_fixed" not in first):
                    cuts = sorted(m for m,v in hit.items() if v.bit_count()<len(names))
                    for a,b,u in combinations(cuts,3):
                        x,y,v = hit[a],hit[b],hit[u]
                        if x&y and x&v and y&v and not x&y&v:
                            example("arbitrary",(a,b,u),(x,y,v))
                            if "?" not in lock:
                                example("arbitrary_fixed",(a,b,u),(x,y,v))
                            break
        print("literal",n,len(tests),list(first),flush=True)
    check(next(prior,None) is None,"missed physical control")
    save(dest/"s35-separator-physical.tsv",
         "tips input lock trees candidates none one two all waivable signed_checks sha256",tests)
    save(dest/"s35-separator-boundary.tsv",
         "event tips rows markers lock score trees x_y_z xy xz yz tree_xy tree_xz tree_yz",first.values())


def grammar(g,present,absent):
    # For every reachable node, collect its clade union as a bit set.
    # A product permits every cross pair. A sum permits no cross pair.
    live = [0]*len(g.mask)
    size = [0]*len(g.mask)
    for z in g.used:
        m = g.mask[z]
        if m in absent or any(m&x and m&~x and x&~m for x in present):
            continue
        if not g.kinds[z]:
            live[z],size[z] = 1<<m,1
        elif g.kinds[z]==2:
            for x in g.arcs[z]:
                live[z] |= live[x]
                size[z] += size[x]
        else:
            x,y = g.arcs[z]
            if live[x] and live[y]:
                live[z] = live[x]|live[y]|(1<<m)
                size[z] = size[x]*size[y]
    seen,rules = {g.root},set()
    pairs = {}
    for z in reversed(g.used):
        if z not in seen:
            continue
        m = g.mask[z]
        if g.kinds[z]==2:
            seen.update(t for t in g.arcs[z] if live[t])
        elif g.kinds[z]:
            x,y = g.arcs[z]
            seen.update((x,y))
            rules.add((g.mask[x],g.mask[y]))
            pairs[m] = pairs.get(m,0)|live[z]
            for a,b in ((x,y),(y,x)):
                group = live[a]
                while group:
                    bit = group & -group
                    leaf = bit.bit_length()-1
                    pairs[leaf] = pairs.get(leaf,0)|live[b]
                    group ^= bit
    check((sum(1<<u for u in pairs))==live[g.root],"missed clade")
    return size[g.root],rules,pairs


def extra(dest):
    records = []
    for m in (5,6):
        for idx,parents in enumerate(shapes(m)):
            # Every bag has at most three incident tree edges. The S32
            # grammar then fits its default pivot guard even at the root.
            if max(parents.count(v)+int(v!=0) for v in range(m))>3:
                continue
            z = Pair(data(parents))
            g = Compiler(z.rows).graph
            for symbols in product("-?+",repeat=m-1):
                lock = "".join(symbols)
                # Full ternary filters at five bags. At six use every
                # fully specified filter, plus the completely open one.
                if m==6 and "?" in lock and lock!="?"*(m-1):
                    continue
                cond = locks(z,symbols)
                size,rules,pairs = grammar(g,**cond)
                tally = Counter()
                decisions = 0
                for a,b,u in queries(pairs):
                    k = bool(pairs[a]>>b&1)+bool(pairs[u]>>a&1)+bool(pairs[u]>>b&1)
                    tally[k] += 1
                    check((k==3)==((a,b) in rules),"pairwise counterexample in grammar")
                    if tally[k]==1 or tally[k]%127==0:
                        d = z.decide(a,b,**cond)
                        check(bool(d)==(k==3),"decision disagrees")
                        if d:
                            t = z.witness(a,b,**cond)
                            living = {1<<i:(1<<i,) for i in range(z.n)}
                            for mask in t:
                                l,r = [m for m in living if m&mask==m]
                                living[mask] = pair(living.pop(l),living.pop(r))
                            tree = living[z.tips]
                            check(g.unrank(g.rank(tree))==tree and cond["present"]<=set(t)
                                  and not cond["absent"].intersection(t),"bad grammar witness")
                        decisions += 1
                check(tally[3]==len(rules),"missing rule from census")
                records.append((z.n,idx,",".join(map(str,parents)),lock,size,len(g.used),len(pairs),
                                sum(tally.values()),*(tally[k] for k in range(4)),decisions))
            print("grammar",m,idx,len(g.used),len(records),flush=True)
    save(dest/"s35-separator-grammar.tsv",
         "tips input parents lock trees reachable clades candidates none one two all direct",records)


if __name__=="__main__":
    for job in sys.argv[2:]:
        globals()[job](Path(sys.argv[1]))
