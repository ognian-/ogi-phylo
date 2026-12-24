"""Cross the paid starts with both centroid rules after registration.

Identical ceilings on the same input induce identical continuations.
We share a calculation for those ceilings and charge it to every arm.
Stop each at the first unaffordable join, counting the last complete bill.
"""
from argparse import ArgumentParser
from collections import defaultdict
from hashlib import sha256
from pathlib import Path

from campaign import table
from optimal import check
from u30_run import rows
from u30_suffix import Refusal, expand, trace
from u31_check import digest
from u31_windows import Local
from u32_blocks import Screened
from u32_center import Center, BILL, orient
from u32_walk import ARMS

FIELDS = ("group region arm suffix cap prefix price total status score lower known upper "
          +BILL+" nodes name_digest trace_digest")
SUMMARY = "group arm suffix factor cases grammar score proof ties full_work refusal_work"


def suffix(cls,r,cap,work,truth):
    engine = cls(r,cap,work)
    status,trees,graph,states = "refused","-","-",0
    try:
        root, = engine.solve_center()
        lines,heads = trace([root])
        keys = expand(lines,heads,engine.r.all)
        names = {orient(t,engine.ua) for t in keys}
        trees = digest(names)
        check(trees==truth["sha256"] and root.count==len(names)==len(keys)==int(truth["count"])
              and root.cost==int(truth["optimum"]),"changed named winners")
        graph = sha256(repr((lines,heads)).encode()).hexdigest()
        status,states = "complete",len(lines)
    except Refusal:
        pass
    check(set(engine.meter)<=set(BILL.split()) and engine.meter.total()<=work,"bad continuation fee")
    return engine.meter.total(),status,tuple(engine.meter[k] for k in BILL.split()),states,trees,graph


def acquire(folder,src):
    report = []
    for group in ("real","donor","random","challenge"):
        challenge = group=="challenge"
        where = src/group
        truth = {z["region"]:z for z in rows(src/("u32-challenge.tsv" if challenge else "u32-verification.tsv"))
                 if challenge or z["group"]==group}
        paid = defaultdict(list)
        for z in rows(where/"ledger.tsv"):
            paid[z["region"],z["arm"]].append(z)
        for raw in rows(where/"inputs.tsv"):
            r = Local(raw)
            z = truth[r.name]
            limit = 216*r.quota
            for name,cls in (("CENTER",Center),("BLOCKS",Screened)):
                cache = {}
                for arm in (("PR",) if challenge else ARMS):
                    pre = paid[r.name,arm][-2]
                    p,cap = int(pre["work"]),int(pre["score"])
                    key = cap,limit-p
                    if key not in cache:
                        value = cache.get((cap,None))
                        if value is None or value[0]>limit-p:
                            value = suffix(cls,r,cap,limit-p,z)
                        if value[1]=="complete":
                            cache[cap,None] = value
                        cache[key] = value
                    work,status,fees,nodes,trees,dag = cache[key]
                    bounds = (z["optimum"],)*2+(z["count"],)*2 if status=="complete" else (
                        cap,pre["lower"],pre["known"],pre["upper"])
                    report.append((group,r.name,arm,name,limit,p,cap,p+work,status,*bounds,*fees,nodes,trees,dag))
            print(group,r.name,flush=True)
    table(folder/"u32-cross.tsv",FIELDS,report)


def summary(folder,src,dest):
    old = {(z["group"],z["region"],z["arm"]):z for z in rows(src/"u32-results.tsv")}
    blocks = {z["region"]:z for z in rows(src/"challenge/blocks.tsv")}
    prefix = defaultdict(list)
    for group in ("real","donor","random","challenge"):
        for r in rows(src/group/"ledger.tsv"):
            if r["step"] not in ("complete","refused"):
                prefix[group,r["region"],r["arm"]].append(r)
    attempts = rows(folder/"u32-cross.tsv")
    check(len(attempts)==len({(r["group"],r["region"],r["arm"],r["suffix"]) for r in attempts})==848,
          "incomplete design")
    stats = defaultdict(list)
    for z in attempts:
        group,name,arm,kind = (z[k] for k in ("group","region","arm","suffix"))
        a = old[group,name,arm]
        cap,p,c,w = (int(z[k]) for k in ("cap","prefix","price","total"))
        n = int(a["n"])
        done = z["status"]=="complete"
        check(cap==216*n*2**(n-1) and p==int(a["prefix"]) and c==int(a["before"]) and
              w==p+sum(int(z[k]) for k in BILL.split())<=cap,"unmatched continuation")
        if done:
            check(z["score"]==z["lower"]==a["optimum"] and z["known"]==z["upper"]==a["count"]
                  and int(z["nodes"])>0,"invalid return")
        else:
            check(z["status"]=="refused" and z["score"]==a["before"] and z["known"]==a["prefix_known"]
                  and z["lower"]==a["floor"] and z["name_digest"]==z["trace_digest"]=="-","invalid refusal")
        if kind=="CENTER" and arm=="PR":
            b = old[group,name,kind]
            check(z["total"]==b["work"] and z["status"]==b["status"],"centroid changed")
        if group=="challenge" and kind=="BLOCKS":
            b = blocks[name]
            check(done==bool(int(b["fits"])) and (not done or w==int(b["total"])),"block drift")
        for factor in (6,18,54,216):
            budget = factor*(cap//216)
            stages = prefix[group,name,arm]
            prior = next(r for r in reversed(stages) if int(r["work"])<=budget)
            closed = done and w<=budget
            score = closed or prior["score"]==a["optimum"]
            proof = closed or prior["score"]==prior["lower"]
            ties = int(a["count"]) if closed else (int(prior["known"]) if score else 0)
            for panel in ([group] if group=="challenge" else [group,"all"]):
                stats[panel,arm,kind,factor].append((closed,score,proof,ties,w,w if not done else 0))
    table(dest/"u32-cross-summary.tsv",SUMMARY,[(*key,len(v),*map(sum,zip(*v,strict=True))) for key,v in stats.items()])


if __name__=="__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("folder",type=Path)
    p.add_argument("unified",type=Path)
    p.add_argument("--check",type=Path)
    a = p.parse_args()
    if not a.check:
        a.folder.mkdir()
        acquire(a.folder,a.unified)
    summary(a.folder,a.unified,a.check or a.folder)
