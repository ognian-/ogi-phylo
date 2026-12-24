"""Audit U32 physical moves, conditional prices, named grammar outputs and work."""
from argparse import ArgumentParser
from collections import defaultdict
from dataclasses import astuple
from pathlib import Path

from campaign import table
from optimal import check
from u29_region import PUB, encode, nodes, pair, project, volume
from u30_axis import exchange
from u30_joint import BILL
from u30_oracle import decode
from u30_run import rows, STATUS
from u30_suffix import expand
from u30_walk import Engine
from u31_check import collect, digest, family, ints
from u31_windows import Local, real
from u32_center import BILL as CENTRE, orient
from u32_inputs import A31, PANELS, boundary, donors, windows
from u32_walk import ARMS

PREVIOUS = {"PBGP":("PBGP",0),"PR":("P",3),"PBGPR":("PBGP",3)}


def move_set(t):
    """Prune by restricting to the complement, then subdivide each remaining edge."""
    def insert(k,leaf):
        yield pair(k,leaf)
        if len(k)==3:
            for a,b in (k[1:],k[:0:-1]):
                for child in insert(a,leaf):
                    yield pair(child,b)
    result = set()
    for part in nodes(t):
        if part is not t:
            result.update(insert(project(t,(t[0]^part[0],)),part))
    result.remove(t)
    return result


def group_by(z):
    return z["region"],z["arm"]


def run_check(r, arm, line, history, steps, scans, graph, best, count):
    def grade(entry, state, charge, seed):
        check((charge,*astuple(state))==ints(entry,"work "+STATUS) and
              encode(seed)==entry["champion"] and state.lower<=best<=state.score and
              state.upper>=count and (state.score>best or state.known<=count) and
              0<=state.strict<=state.upper and (state.score==best or state.strict>=count)
              and (state.score!=state.lower or not state.strict), "bad intermediate state")
        check(r.price(seed)==state.score, "bad intermediate price")

    e = Engine(r,False)
    board = e.boards["P"]
    prefix = "P" if arm in ("P","PR") else "PBGP"
    for j,k in enumerate(prefix):
        bill,read = e.execute(k)
        grade(history[j],read,e.meter.total(),board.best)
        check(history[j]["step"]==prefix[:j+1], "prefix history")
        if not j:
            old = (board.score,board.best)
    check(ints(line,"physical partitions restricted verify_prefix")==
          tuple(e.meter[k] for k in ("physical","proof","chart","verify")), "prefix prices")
    check(len(history)==len(prefix)+len(scans)+1 and len(steps)==len(history),"partial history")
    clock = 0,0
    for ts,entry in zip(steps,history,strict=True):
        current = ints(ts,"cpu_ns wall_ns")
        check(all(x>=y for x,y in zip(current,clock)) and entry["step"]==ts["step"],"clock order")
        clock = current
    cache = {t:r.price(t) for t in e.seen}
    entered = len(cache)
    waiting = {}
    if arm in ("PR","PBGPR","BOTH"):
        waiting["new"] = board.score,board.best
        if arm=="BOTH" and old[1]!=board.best:
            waiting["old"] = old
    i = reused = 0
    for step in (1,2,3):
        following = {}
        visited = set()
        for lane,(cost,seed) in waiting.items():
            if seed in visited or board.score==read.lower:
                continue
            visited.add(seed)
            s = scans[i]
            name = lane+str(step)
            check(s["step"]==name==history[len(prefix)+i]["step"] and s["origin"]==lane and
                  s["start"]==encode(seed) and cost==int(s["before"]), "unlicensed seed")
            candidates = move_set(seed)
            shared = 0
            for t in candidates:
                if t in cache:
                    shared += 1
                else:
                    cache[t] = r.price(t)
                    board.admit(t,cache[t])
            reused += shared
            val,target = min((cache[t],t) for t in candidates)
            check(encode(target)==s["best"] and ints(s,"fan hits fresh best_price continued")==
                  (len(candidates),shared,len(candidates)-shared,val,int(val<cost)), "wrong regraft")
            if val<cost:
                following[lane] = val,target
            read = e.read()
            grade(history[len(prefix)+i],read,e.meter.total()+(len(cache)-entered)*r.size,board.best)
            i += 1
        waiting = following
    priced = len(cache)-entered
    check(i==len(scans) and ints(line,"scans repeats priced extra setup")==
          (i,reused,priced,r.size*priced,(r.size+1)**2+r.size), "physical overdraft")
    last = history[-1]
    work = int(line["total"])
    check(last["step"]==line["status"] and work==int(last["work"])<=216*r.quota and
          work==int(history[-2]["work"])+sum(ints(line,"setup "+BILL+" return")), "invalid charge")
    directions = {0:r.above,**r.tips}
    bit = min(directions, key=lambda a: (sum(r.f.join(directions[a],v)[1] for v in directions.values()),a))
    check(int(line["direction"])==bit and len(graph)==int(line["nodes"]) and
          sum(t["edges"].count("/") for t in graph)==int(line["rules"]), "orientation or graph")
    if line["status"]=="refused":
        check(not graph and line["roots"]=="-" and line["return"]=="0", "published refusal")
        grade(last,read,work,board.best)
        return None
    check(line["status"]=="complete" and ints(line,"return verify")== (r.size,r.size)
          and ints(last,STATUS)==(best,best,0,count,count), "bad family receipt")
    out = family(graph,line["roots"],bit,r)
    check(len(out)==count and decode(last["champion"],r.all) in out,"unwitnessed chart")
    return out


def verify(root,run,dest):
    old = rows(root/A31/"unified/u31-regraft.tsv")
    regression = {(z["region"],z["prefix"],int(z["scans"])):z for z in old}
    baseline = {z["region"]:z for z in rows(root/A31/"unified/u31-results.tsv")
                if z["arm"]=="P" and z["screened"]==z["rotate"]=="1"}
    held = {z["region"]:z for z in rows(PUB/"A31-B31/u31-verification.tsv")}
    answers = []
    grants = []
    for group in PANELS:
        f = run/group
        live = {"real":windows(root),"donor":donors(root,grants),"regression":real(root)}.get(group)
        inputs = rows(f/"inputs.tsv")
        oracle = rows(f/"oracle.tsv")
        attempts = rows(f/"runs.tsv")
        stages,timing,scans,graph = [collect(f/(key+".tsv"),group_by) for key in ("ledger","clocks","scans","dag")]
        index = {(z["region"],arm) for z in inputs for arm in ARMS}
        check(stages.keys()==timing.keys()==index and graph.keys()<=index and scans.keys()<=index and
              len(attempts)==len(index)==5*len(inputs) and set(map(group_by,attempts))==index,"missing arm")
        book = {group_by(z):z for z in attempts}
        cdata = {z["region"]:z for z in rows(f/"center.tsv")}
        cnodes = collect(f/"center-dag.tsv",lambda z:z["region"])
        prior = {}
        for raw,truth in zip(inputs,oracle,strict=True):
            r = Local(raw)
            name = r.name
            best,count = ints(truth,"optimum count")
            check(truth["region"]==name and int(truth["total"])==volume((r.all,))==int(raw["total"]) and
                  ints(raw,"score lower quota")== (r.score,r.lower,r.quota) and
                  r.lower<=best<=int(truth["cap"])<=r.score and 0<count<=int(truth["tested"]),"oracle")
            original = None
            if group in ("real","donor") or (group=="regression" and r.panel in ("natural","shuffled")):
                original = next(live)
                check(tuple(map(str,boundary(original)))==tuple(raw.values()),"changed exterior")
            solution = None
            done = 0
            for arm in ARMS:
                k = name,arm
                line = book[k]
                out = run_check(r,arm,line,stages[k],timing[k],scans[k],graph[k],best,count)
                if out is not None:
                    check(solution is None or solution==out,"disagreeing DAGs")
                    solution = out
                    done += 1
                if group=="regression" and name!="reversal":
                    if arm in PREVIOUS:
                        z = regression[name,*PREVIOUS[arm]]
                        check(z["status"]==line["status"] and z["total"]==line["total"]
                              and z["returned"]==stages[k][-1]["score"],"U31 regraft drift "+str(k))
                    if arm=="P":
                        z = baseline[name]
                        check(z["work"]==line["total"] and z["status"]==line["status"],"U31 drift")
            if group=="regression" and name=="reversal":
                check([int(stages[name,x][-2]["score"]) for x in ARMS]==[34,31,32,32,31],"lost reversal")
            center = cdata[name]
            fee,cap = ints(stages[name,"PR"][-2],"work score")
            check(ints(center,"prefix cap")== (fee,cap) and
                  int(center["total"])==fee+sum(ints(center,CENTRE))<=216*r.quota, "retrospective charge")
            if center["status"]=="complete":
                lines = [(*ints(z,"node mask count"),z["edges"]) for z in cnodes[name]]
                check(0<len(lines)==int(center["nodes"]),"missing centered grammar")
                vals = expand(lines,center["roots"],r.all*2+1)
                result = {orient(t,r.all+1) for t in vals}
                check(len(vals)==len(result)==count and ints(center,"score trees")== (best,count)
                      and digest(result)==center["sha256"] and (solution is None or result==solution),
                      "centroid disagreement")
                solution = result
            else:
                check(not cnodes[name] and center["status"]=="refused" and center["roots"]=="-",
                      "center overload")
            sha = "-"
            ident = name.removesuffix("-shuffled")
            if solution is not None:
                sha = digest(solution)
                check(all(r.price(t)==best for t in solution),"mismatched physical optimum")
                if original:
                    check(ident not in prior or prior[ident]==sha, "mismatched paired exterior")
                    if ident not in prior:
                        check(all(original.full(t)==best for t in solution),"mismatched full graft")
                        prior[ident] = sha
            if group=="regression" and name!="reversal":
                check((best,count)==ints(held[name],"optimum count") and sha==held[name]["sha256"],"U31 answer")
            answers.append((group,name,r.panel,r.size,int(original.fresh) if original else "-",
                            r.score,r.lower,best,count,done,center["status"],sha))
            print(group,name,best,count,done,center["status"],flush=True)
        if live:
            check(next(live,None) is None,"unused source")
    check(len(grants)==10 and [tuple(map(str,x)) for x in grants]==
          [tuple(r.values()) for r in rows(run/"u32-conditions.tsv")],"changed grant")
    table(dest/"u32-verification.tsv","group region panel n fresh score lower optimum count closed center sha256",answers)


if __name__=="__main__":
    p = ArgumentParser(description=__doc__)
    for name in ("root","run","dest"):
        p.add_argument(name,type=Path)
    a = p.parse_args()
    verify(a.root,a.run,a.dest)
