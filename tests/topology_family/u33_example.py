"""Reproduce the two reduced obstructions directly from tracked alignments.

Run without options for the eight-site case. --all also tries the
fifteen-site example. --edits repeats the last single-deletion sweep.
No external results archive, oracle executable or native build required.
"""
from argparse import ArgumentParser

from optimal import check
from u29_region import PUB
from u30_run import rows
from u30_suffix import Refusal, expand, trace
from u31_check import ints, digest
from u31_shrink import local
from u31_windows import Local, HEAD
from u32_center import orient
from u32_inputs import synthetic
from u33_cover import Cover
from u33_shrink import test
from u33_walk import attempt

DATA = PUB/"A33-B33"


def example(name,z,edits):
    patterns = {tuple(sorted(v[k] for k in "xyz")) for v in rows(PUB/"A32-B32/s32-triples.tsv")}
    raw = synthetic(name,"minimal",z["ua"],z["words"].split(","),z["start"])
    src = dict(zip(HEAD.split(),raw,strict=True))
    r = Local(src)
    limit = 216*r.quota
    print(name,"tips",r.size,"sites",r.width,"ceiling",limit,flush=True)
    truth = None
    for policy in ("BLOCKS","BOTH"):
        run,history,*_ = attempt(r,policy)
        bill,cap = history[-2][3:5]
        if policy=="BLOCKS":
            check(run[-8]=="refused" and (bill,cap)==ints(z,"prefix price"),"lost obstruction")
        print(policy,"prefix",bill,"price",cap,"plain",run[-8],run[-10],flush=True)
        engine = Cover(r,cap,patterns,True)
        engine.left = limit-bill
        try:
            head, = engine.solve_center()
        except Refusal:
            check(policy=="BLOCKS" and r.width==8,"unexpected refusal")
            print(policy,"cover refused",bill+engine.meter.total(),flush=True)
            continue
        graph,heads = trace([head])
        trees = {orient(t,engine.ua) for t in expand(graph,heads,engine.r.all)}
        check((head.cost,head.count)==ints(z,"optimum count") and len(trees)==head.count
              and all(r.price(t)==head.cost for t in trees),"wrong solution")
        check(truth is None or truth==trees,"distinct solutions")
        truth = trees
        print(policy,"cover complete",bill+engine.meter.total(),"optimum",head.cost,
              "count",head.count,"names",digest(trees),flush=True)
    check(truth is not None,"no solution")
    if edits:
        for i in range(r.size+r.width):
            tips = tuple(j for j in range(r.size) if j!=i)
            sites = tuple(j for j in range(r.width) if j+r.size!=i)
            check(not test(local(src,tips,sites))[-1],"survived deletion")
        print("All",r.size+r.width,"one-step deletions fit.",flush=True)


if __name__=="__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("--all",action="store_true")
    p.add_argument("--edits",action="store_true")
    a = p.parse_args()
    reduced = {z["region"]:z for z in rows(DATA/"u33-shrink.tsv")}
    for name,z in reduced.items():
        if a.all or z["width"]=="8":
            example(name,z,a.edits)
