"""Exploratory U33. Solve the overlap among exterior pair and triple obstructions."""
from argparse import ArgumentParser
from collections import Counter
from itertools import product
from pathlib import Path
from time import perf_counter_ns,process_time_ns

from campaign import table
from optimal import check
from u29_region import PUB, encode, leaves
from u30_run import rows
from u30_suffix import Refusal, expand, trace
from u31_check import digest, ints
from u31_windows import Local, shuffle
from u32_center import orient
from u32_inputs import HEAD, synthetic
from u32_support import support, signature
from u33_packing import Packing, targets


def minimum(obligations,counts):
    """Minimum unit-cost transversal. Partition on a high-degree column."""
    memo = {frozenset():0}
    def solve(edges):
        if edges in memo:
            return memo[edges]
        counts["decisions"] += 1
        degrees = Counter(b for e in edges for b in leaves(e))
        v = max(degrees,key=lambda b:(degrees[b],b))
        # Pay v, or keep it and meet every incident edge another way.
        other = frozenset(e for e in edges if not e&v)
        pay = 1+solve(other)
        forced = 0
        smaller = set()
        for e in edges-other:
            x = e^v
            if x.bit_count()==1:
                forced |= x
            else:
                smaller.add(x)
        keep = forced.bit_count()
        if keep<pay:
            keep += solve(frozenset(e for e in other|smaller if not e&forced))
        answer = min(pay,keep)
        memo[edges] = answer
        return answer
    return solve(frozenset(obligations))


class Cover(Packing):
    def extra(self,rest):
        if rest in self.cache:
            return self.cache[rest]
        meter = self.work
        obligations = set()
        for mask,edges in self.circuits:
            meter["pairs"] += 1
            # Track component ids independently of the greedy test.
            labels = list(range(8))
            for x,y,m in edges:
                if rest&m:
                    i = labels[x.bit_length()-1]
                    j = labels[y.bit_length()-1]
                    if i==j:
                        obligations.add(mask)
                        meter["pair_hits"] += 1
                        break
                    labels = [i if z==j else z for z in labels]
        for five,x,y,z in self.triples:
            if five&rest!=five:
                continue
            meter["triples"] += 1
            for a,b,c in product(leaves(x),leaves(y),leaves(z)):
                if (a|b) in obligations or (a|c) in obligations or (b|c) in obligations:
                    continue
                obligations.add(a|b|c)
        meter["triple_hits"] += sum(e.bit_count()==3 for e in obligations)
        cost = minimum(obligations,meter)
        self.stamp.update(repr((rest,sorted(obligations),cost)).encode())
        self.cache[rest] = cost
        return cost


def controls(patterns):
    from random import Random
    rand = Random("U33/cover")
    for n in range(3,10):
        for _ in range(100):
            marks = {sum(rand.sample(list(leaves((1<<n)-1)),rand.choice((2,3))))
                     for j in range(rand.randrange(1,21))}
            need = min(x.bit_count() for x in range(1<<n) if all(x&m for m in marks))
            check(need==minimum(marks,Counter()),"wrong overlapping charge")
    for cols in sorted(patterns):
        a,*t = map("".join,zip(*cols,strict=True))
        raw = synthetic("triple","check",a,t,encode(shuffle(4,"U33/triple")))
        r = Local(dict(zip(HEAD.split(),raw,strict=True)))
        for cls in (Packing,Cover):
            v = cls(r,r.score,patterns,True)
            check(v.extra(v.r.all)==1 and not v.work["pair_hits"] and v.work["triple_hits"]==1,
                  "missed minimal triple")


def instances(root):
    for name,r,z in targets(root):
        yield ("hard",name,r,*ints(z,"prefix price optimum count reopened"),None)
    for raw,z in zip(rows(root/"random/inputs.tsv"),rows(root/"verified-random.tsv"),strict=True):
        r = Local(raw)
        folder = root/"random"/r.name
        pre = [v for v in rows(folder/"ledger.tsv") if v["arm"]=="BLOCKS"][-2]
        original, = [v for v in rows(folder/"runs.tsv") if v["arm"]=="BLOCKS"]
        charge = int(original["total"]) if original["status"]=="complete" else "-"
        yield ("random",r.name,r,*ints(pre,"work score"),*ints(z,"optimum count"),charge,z["sha256"])


def run(root,dest):
    patterns = {tuple(sorted(z[v] for v in "xyz")) for z in rows(PUB/"A32-B32/s32-triples.tsv")}
    controls(patterns)
    report,times = [],[]
    for group,name,r,fee,cap,best,count,original,ref in instances(root):
        cpu,wall = process_time_ns(),perf_counter_ns()
        engine = Cover(r,cap,patterns,True)
        limit = 216*r.quota
        if group=="random":
            engine.left = limit-fee
        names = stamp = "-"
        try:
            head, = engine.solve_center()
            graph,heads = trace([head])
            stamp = signature(*support(graph,heads,engine.ua))
        except Refusal:
            check(original=="-" or original==limit,"lost closure")
        times.append((name,process_time_ns()-cpu,perf_counter_ns()-wall))
        if stamp!="-":
            out = {orient(t,engine.ua) for t in expand(graph,heads,engine.r.all)}
            names = digest(out)
            check((ref is None or names==ref) and head.cost==best and head.count==len(out)==count
                  and all(r.price(t)==best for t in out),"invalid solution")
        meter = engine.work
        work = fee+engine.meter.total()
        report.append((group,name,r.size,r.width,fee,cap,best,count,limit,original,work,
                       int(work<=limit and names!="-"),*(meter[k] for k in
                       "partitions pairs triples pair_hits triple_hits decisions".split()),
                       len(engine.cache),sum(engine.cache.values()),engine.stamp.hexdigest(),names,stamp))
        print(group,name,original,work,report[-1][11],flush=True)
    table(dest/"u33-cover.tsv",("group region n width prefix price optimum count ceiling plain spent fits "+
          "partitions pairs triples pair_hits triple_hits decisions masks credits witness names support"),report)
    table(dest/"u33-cover-time.tsv","region cpu_ns wall_ns",times)


if __name__=="__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("folder",type=Path)
    p.add_argument("dest",type=Path)
    a = p.parse_args()
    run(a.folder,a.dest)
