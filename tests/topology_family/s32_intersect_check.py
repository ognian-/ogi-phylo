"""Audit signed products and find the smallest pairwise-possible joint refusal."""
from argparse import ArgumentParser
from collections import Counter
from itertools import combinations
from pathlib import Path
from random import Random

from campaign import table
from optimal import brute, check, clades, trees
from s31_guard import columns, fixtures
from s32_core_check import replay
from s32_cores import OneSite, joint_index
from s32_insert import masks
from s32_intersect import Intersection, Limit, indicator, mass
from u29_region import encode, nodes
from u30_suffix import expand, trace
from u31_windows import Local, shuffle
from u32_blocks import Screened
from u32_center import orient
from u32_inputs import HEAD, synthetic
from u32_support import support


def align(cols):
    return tuple(map("".join,zip(*cols,strict=True)))


def controls(dest):
    def verify_index(g):
        check(g.count==sum(c*mass(g.ua.bit_length()-1,t) for t,c in indicator(g).items()),
              "lost conditioned clade")
    verify_index(OneSite("A","ACCG").section(7))
    panel = []
    for j,(tag,n,cols) in enumerate(fixtures()):
        ua,*tips = align(cols)
        f = Intersection(ua,tips)
        g = joint_index(ua,tips)
        if g is not None:
            check((g.score,g.count)==(f.score,f.count),"single-partition disagreement")
            verify_index(g)
            continue
        best,names = brute(ua,tips)
        expected = names if best==f.score else set()
        check(best>=f.score and f.count==len(expected),"joint count")
        for t in trees(n):
            key = clades(t)[1]
            check(f.support(*key)==int(key in expected),"indicator mismatch")
        freq = Counter()
        for key in expected:
            replay(ua[0],"".join(t[0] for t in tips),key,freq)
        tested = 0
        for xs in masks(n):
            value = f.support(*xs) if len(xs)==1 else f.rule(*xs)
            check(value==freq[xs],"joint support")
            tested += 1
        panel.append((j,tag,n,f.score,best,len(names),f.count,f.products,f.peak,len(f.terms),tested))
    check(len(panel)==432,"joint coverage changed")
    table(dest/"s32-products.tsv","id group n floor optimum trees at_floor products peak terms queries",panel)


def triples(dest):
    rows = []
    for n in range(2,5):
        seqs = [x for x in columns(n) if sum(v>=2 for v in Counter(x).values())>=2]
        named = [clades(t)[1] for t in trees(n)]
        families = {c:brute(c[0],c[1:])[1] for c in seqs}
        for j,cols in enumerate(combinations(seqs,3)):
            ua,*tips = align(cols)
            f = Intersection(ua,tips)
            pair = [len(families[x]&families[y]) for x,y in combinations(cols,2)]
            exact = set.intersection(*(families[x] for x in cols))
            check(len(exact)==f.count and all(f.support(*key)==int(key in exact) for key in named),
                  "wrong signed triple")
            if not min(pair) or f.count:
                continue
            best,truth = brute(ua,tips)
            check(best>f.score,"wrong floor")
            name = f"triple-{j}"
            raw = synthetic(name,"triple",ua,tips,encode(shuffle(n,"S32/"+name)))
            r = Local(dict(zip(HEAD.split(),raw,strict=True)))
            engine = Screened(r,r.score,216*r.quota)
            root, = engine.solve_center()
            lines,heads = trace([root])
            observed = {tuple(sorted(v[0] for v in nodes(orient(t,engine.ua)) if len(v)>1))
                        for t in expand(lines,heads,engine.r.all)}
            check(best==root.cost and root.count==len(truth) and observed==truth,"chart mismatch")
            rows.append((n,j,*cols,*pair,f.score,best,len(truth),engine.meter.total()))
    check(len(rows)==200 and all(z[0]==4 for z in rows),"triple boundary")
    table(dest/"s32-triples.tsv","tips index x y z xy xz yz floor optimum trees joins",rows)


def forest(tips):
    # The observed states of two columns induce a bipartite graph.
    components = [{(j,x)} for j in (0,1) for x in "ACGT"]
    for a,b in sorted(set(tips)):
        x = next(c for c in components if (0,a) in c)
        y = next(c for c in components if (1,b) in c)
        if x is y:
            return False
        x.update(y)
        components.remove(y)
    return True


def stress(dest):
    result = []
    rng = Random("S32/two-columns")
    for n in (8,10,12,17,31,63,127):
        for j,edges in enumerate(("AA AC CC CG GG GT TT","AA AC CA GG GT TT",
                                  "AA AC CA CC GG GT TT","AA CC GG TT","AA AC CC CG GG GT TT TA")):
            pairs = edges.split()
            cells = pairs+rng.choices(pairs,k=n+1-len(pairs))
            rng.shuffle(cells)
            ua,*tips = cells
            f = Intersection(ua,tips)
            check((f.count>0)==forest(cells),"cycle test")
            cols = align(cells)
            aliases = align([cols[0],cols[1],cols[0].translate(str.maketrans("ACGT","TAGC"))])
            other = Intersection(aliases[0],aliases[1:])
            check(f.count==other.count and f.terms==other.terms,"copy multiplication")
            calculated = 0
            if n<=12:
                raw = synthetic("cells","pair",ua,tips,encode(shuffle(n,"S32/"+str((j,n)))))
                r = Local(dict(zip(HEAD.split(),raw,strict=True)))
                engine = Screened(r,r.score,216*r.quota)
                root, = engine.solve_center()
                check((root.cost==f.score)==bool(f.count),"wrong floor recognition")
                if f.count:
                    check(f.count==root.count,"wrong pair mass")
                    clade,rule = support(*trace([root]),engine.ua)
                    for x,v in clade.items():
                        check(f.support(x)==v,"chart clade")
                    for (x,y),v in rule.items():
                        check(f.rule(x,y)==v,"chart rule")
                    calculated = len(clade)+len(rule)
            result.append((n,j,edges.replace(" ",","),f.score,f.count,f.products,f.peak,len(f.terms),calculated))
    table(dest/"s32-grids.tsv","tips id cells floor at_floor products peak terms frequencies",result)
    try:
        Intersection("AA",["AC","CA","CC"],limit=0)
    except Limit:
        return
    raise AssertionError("budget failure mistaken for empty section")


if __name__=="__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("dest",type=Path)
    folder = p.parse_args().dest
    triples(folder)
    stress(folder)
    controls(folder)
