"""Post hoc combination of the paid two-seed walk and overlapping obstructions."""
from argparse import ArgumentParser
from pathlib import Path
from time import process_time_ns, perf_counter_ns

from campaign import table
from optimal import check
from u29_region import PUB
from u30_run import rows
from u30_suffix import Refusal, expand, trace
from u31_check import ints, digest
from u31_windows import Local
from u32_center import orient
from u32_support import support, signature
from u33_check import certify
from u33_cover import Cover
from u33_packing import targets
from u33_walk import attempt, save_case


def inputs(root):
    for name,r,z in targets(root):
        r.name = name
        yield "hard",r,*ints(z,"optimum count"),None
    for raw,z in zip(rows(root/"random/inputs.tsv"),rows(root/"verified-random.tsv"),strict=True):
        if z["closed"]=="0":
            yield "random",Local(raw),*ints(z,"optimum count"),z["sha256"]


def run(root,dest):
    patterns = {tuple(sorted(z[v] for v in "xyz")) for z in rows(PUB/"A32-B32/s32-triples.tsv")}
    cases = []
    times = []
    for group,r,best,count,expected in inputs(root):
        name = r.name
        folder = root/group/name
        # The registered BOTH prefixes are immutable. Reconstruct BOTH
        # at the two new minima, verifying its entire prefix as well.
        if group=="hard":
            if name.endswith("-full"):
                folder = root/"regression"/name.removesuffix("-full")
            else:
                folder = dest/name
                save_case(folder,[attempt(r,"BOTH")])
                certify(r,folder,best,count,{"graphs":set()},("BOTH",),216)
        def both(book):
            return [z for z in rows(folder/(book+".tsv")) if z["arm"]=="BOTH"]
        prefix = both("ledger")[-2]
        price,fee = ints(prefix,"score work")
        original, = both("runs")
        limit = 216*r.quota
        cpu,wall = process_time_ns(),perf_counter_ns()
        engine = Cover(r,price,patterns,True)
        engine.left = limit-fee
        names = stamp = "-"
        try:
            head, = engine.solve_center()
            graph,heads = trace([head])
            stamp = signature(*support(graph,heads,engine.ua))
        except Refusal:
            pass
        times.append((name,process_time_ns()-cpu,perf_counter_ns()-wall))
        if stamp!="-":
            out = {orient(t,engine.ua) for t in expand(graph,heads,engine.r.all)}
            names = digest(out)
            check((expected is None or names==expected) and head.cost==best and head.count==len(out)==count
                  and all(r.price(t)==best for t in out),"invalid solution")
        meter = engine.work
        charge = fee+engine.meter.total()
        check(charge<=limit,"overrun")
        cases.append((group,name,price,fee,best,count,limit,original["total"],original["status"],charge,
                      int(names!="-"),*(meter[k] for k in "partitions pairs triples decisions".split()),
                      engine.stamp.hexdigest(),names,stamp))
        print(name,price,best,charge,cases[-1][10],flush=True)
    table(dest/"u33-return.tsv",("group region cap prefix optimum count ceiling plain status spent fits "+
          "partitions pairs triples decisions witness names support"),cases)
    table(dest/"u33-return-time.tsv","region cpu_ns wall_ns",times)


if __name__=="__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("folder",type=Path)
    p.add_argument("dest",type=Path)
    a = p.parse_args()
    run(a.folder,a.dest)
