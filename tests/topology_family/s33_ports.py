"""Take actual exposed B33 columns through S33 allocation and U33 support."""
from argparse import ArgumentParser
from collections import Counter
from hashlib import sha256
from pathlib import Path

from campaign import table
from optimal import brute, check
from s32_core_check import replay
from s32_insert import masks
from s33_excess import Excess
from s33_positive import Positive
from u29_region import encode, nodes
from u30_run import rows
from u30_suffix import trace, expand
from u31_windows import Local, shuffle, HEAD
from u32_blocks import Screened
from u32_center import orient
from u32_inputs import synthetic
from u32_support import support, signature


def audit(z,frequencies):
    encoded = {int(k):v for k,v in (item.split("=") for item in z["sites"].split(","))}
    check(len(encoded)==5 and int(z["ports"])==6 and
          all(len(v)==6 and set(v)<=set("1248") for v in encoded.values()),"ambiguous ports")
    columns = [v.translate(str.maketrans("1248","ACGT")) for v in encoded.values()]
    ua,*tips = map("".join,zip(*columns,strict=True))
    base = int(z["base"])
    f = Positive(ua,tips)
    g = Excess(ua,tips)
    price,names = brute(ua,tips)
    check(f.count==0 and base+f.score==int(z["bound"]) and price==g.score
          and base+price==int(z["best"])==int(z["packed"]) and len(names)==g.count==int(z["ties"]),
          "joint optimum")
    check(g.meter["joins"]==0 and len(g.allocations)==len(g.blocks)==1,"variable allocation")
    allocation, = g.allocations
    missed = [list(encoded)[i] for j,amount in enumerate(allocation) if amount for i in g.indices[j]]
    check(missed==[274] and g.weights==(2,1) and set(g.indices[0])=={0,1},"wrong failed character")
    # Anchor exposed port 0. The repeated binary cut forces ports
    # 2 through 5 together. These are local ports, not original tip IDs.
    kept, = g.blocks
    free = Positive("A",["A"]*5).section(30)
    def members(index):
        result = set()
        for i in range(index.count):
            key = index.unrank(i)
            check(index.rank(key)==i,"port rank")
            result.add(key)
        return result
    check(members(g)==names==members(free) and kept.support(30)==15,"folded split")
    raw = synthetic("ports","residual",ua,tips,encode(shuffle(5,"S33/ports")))
    r = Local(dict(zip(HEAD.split(),raw,strict=True)))
    engine = Screened(r,r.score,216*r.quota)
    head, = engine.solve_center()
    graph,roots = trace([head])
    clades,rules = support(graph,roots,engine.ua)
    seen = {tuple(sorted(v[0] for v in nodes(orient(t,engine.ua)) if len(v)>1))
            for t in expand(graph,roots,engine.r.all)}
    check(head.cost==price and head.count==len(names) and names==seen,"port chart")
    freq = Counter()
    for tree in names:
        replay(ua[0],"".join(t[0] for t in tips),tree,freq)
    for key in masks(5):
        cut = key if len(key)==1 else (*key,sum(key))
        computed = clades[key[0]] if len(key)==1 else rules[key]
        check(freq[key]==computed==kept.support(*cut)==free.support(*cut),"port support")
        check(frequencies.setdefault(key,computed)==computed,"distinct conditional families")
    tag = sha256(repr(sorted(seen)).encode()).hexdigest()
    return (z["state"],z["exterior_index"],z["interior_index"],z["sites"],base,
            f.score,g.score,base+price,g.count,missed[0],g.meter["products"],g.meter["joins"],
            engine.meter.total(),len(frequencies),tag,signature(clades,rules))


def run(source,dest):
    data = [z for z in rows(source/"d10-distance-resolutions.tsv") if z["side"]=="fresh"]
    check(len(data)==len({(z["state"],z["exterior_index"],z["interior_index"]) for z in data})==9,
          "fresh six-port population")
    frequencies = {}
    report = [audit(z,frequencies) for z in data]
    check(len({z[-2:] for z in report})==1,"different names")
    table(dest/"s33-ports.tsv",("state exterior interior sites base floor price total count missed products "+
          "filter_joins chart_joins queries names support"),report)
    table(dest/"s33-port-support.tsv","clade left right count",
          ((sum(k),*(k if len(k)==2 else ("-","-")),v) for k,v in sorted(frequencies.items())))
    print("S33 verified",len(data),"exposed cases,",len(frequencies),"queries per case")


if __name__=="__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("source",type=Path)
    p.add_argument("dest",type=Path)
    a = p.parse_args()
    run(a.source,a.dest)
