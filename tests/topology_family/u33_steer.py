"""Frozen six-block steering trial. No full chart answers or oracle inputs."""
from argparse import ArgumentParser
from collections import Counter
from copy import copy
from hashlib import sha256
from pathlib import Path
from random import Random
from time import process_time_ns, perf_counter_ns

from campaign import table
from optimal import check
from u29_oracle import catalogue
from u29_region import encode, nodes, pair, productions, project
from u30_run import rows
from u30_suffix import trace, expand
from u30_walk import Engine
from u31_spr import regrafts
from u31_windows import Local
from u32_blocks import Screened
from u32_center import orient
from u32_check import move_set
from u32_support import support, signature
from u33_inputs import GROUPS, LOCK

POLICIES = ("clade","rule","blind","refund")
LIMITS = (1,4,16,64)
KEY = "group region"
FIELDS = KEY+" arm ceiling trials work score ties gain witness"
BASE = KEY+" P seed fee candidates focus setup solve initial optimum count visits clade_reads rule_reads signature"
PRICES = KEY+" arm ordinal topology price clade rule"
TIMES = KEY+" arm ceiling cpu_ns wall_ns"


def focus(r,seed):
    bits = sorted(Random("U33/"+r.name+"/focus").sample(list(r.tips),6))
    mapping = {b:1<<j for j,b in enumerate(bits)}
    def restrict(t):
        def visit(v):
            return (mapping[v[0]],) if len(v)==1 else pair(visit(v[1]),visit(v[2]))
        return visit(project(t,(sum(bits),)))
    # Use the same charged exterior and a subset of its named
    # profiles. Only the projected seed is priced at setup.
    p = copy(r)
    p.size,p.all,p.quota = 6,63,6<<5
    p.tips = {mapping[b]:r.tips[b] for b in bits}
    p.start = restrict(seed)
    p.score = p.price(p.start)
    del p.lower
    return p,restrict,sum(bits)


def elapsed(cpu,wall):
    return process_time_ns()-cpu,perf_counter_ns()-wall


def trial(r,group,records):
    inputs,results,bills,times = records
    key = group,r.name
    cpu,wall = process_time_ns(),perf_counter_ns()
    e = Engine(r,False)
    _,state = e.execute("P")
    seed = e.boards["P"].best
    check(seed in e.seen,"unpaid start")
    blind = sorted(regrafts(seed)-e.seen)
    Random("U33/"+r.name+"/queue").shuffle(blind)
    times.append((*key,"P",0,*elapsed(cpu,wall)))
    cpu,wall = process_time_ns(),perf_counter_ns()
    p,restrict,mask = focus(r,seed)
    engine = Screened(p,p.score,216*p.quota)
    root, = engine.solve_center()
    lines,heads = trace([root])
    joins = engine.meter.total()+p.size
    clades,rules = support(lines,heads,64)
    visits = len(lines)+sum(z[3].count("/") for z in lines)+6
    times.append((*key,"projection",0,*elapsed(cpu,wall)))

    pay,logs = {},[]
    for method in POLICIES:
        cpu,wall = process_time_ns(),perf_counter_ns()
        queue = blind
        if method in ("clade","rule"):
            def priority(t):
                cells = productions(restrict(t))
                if method=="clade":
                    return sum(clades[m] for m,x,y in cells if m!=63)
                return sum(rules[x,y] for m,x,y in cells)
            pay[method] = {t:priority(t) for t in blind}
            queue = sorted(blind,key=pay[method].__getitem__,reverse=True)
        fee = 0 if method=="refund" else joins
        paid = {}
        value,witness,ties = state.score,seed,0
        for limit in LIMITS:
            take = min(len(queue),limit+(joins-fee)//r.size)
            for t in queue[len(paid):take]:
                cost = paid[t] = r.price(t)
                if cost<value:
                    value,witness,ties = cost,t,0
                ties += cost==value
            times.append((*key,method,limit,*elapsed(cpu,wall)))
            results.append((*key,method,limit,take,fee+take*r.size,value,ties,state.score-value,encode(witness)))
        logs.extend((method,j+1,t,c)
                     for j,(t,c) in enumerate(paid.items()))
    bills.extend((*key,m,j,encode(t),c,pay["clade"][t],pay["rule"][t]) for m,j,t,c in logs)
    inputs.append((*key,state.score,encode(seed),e.meter.total(),len(blind),mask,p.size,joins-p.size,
                   p.score,root.cost,root.count,visits,len(blind)*4,len(blind)*5,signature(clades,rules)))

    # Offline only. Compare the candidate universe and the exact six-tip
    # grammar, including every frequency and every projected winning name.
    check(r.price(seed)==state.score and p.price((p.all,))<=p.score,"start or projection price")
    check(move_set(seed)-e.seen==set(blind),"SPR universe")
    prices = {t:p.price(t) for t in catalogue(6)}
    best = min(prices.values())
    winners = {t for t,c in prices.items() if c==best}
    check(len(prices)==945 and len(winners)==root.count and root.cost==min(prices.values())
          and winners=={orient(t,64) for t in expand(lines,heads,127)},"projection")
    check(clades==Counter(v[0] for t in winners for v in nodes(t))
          and rules==Counter((x,y) for t in winners for _,x,y in productions(t)),"frequencies")


def run(folder,dest):
    check(sha256((folder/"registered.txt").read_bytes()).hexdigest()==LOCK,"unregistered inputs")
    values = [],[],[],[]
    for group in GROUPS:
        for raw in rows(folder/group/"inputs.tsv"):
            trial(Local(raw),group,values)
        print(group,len(values[0]),flush=True)
    for (name,header),items in zip((("projections",BASE),("steering",FIELDS),("prices",PRICES),
                                   ("steering-time",TIMES)),values,strict=True):
        table(dest/("u33-"+name+".tsv"),header,items)


if __name__=="__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("folder",type=Path)
    p.add_argument("dest",type=Path)
    a = p.parse_args()
    run(a.folder,a.dest)
