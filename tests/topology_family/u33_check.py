"""Audit U33. Reapply all prefixes, then certify unrooted traces and physical grafts."""
from argparse import ArgumentParser
from collections import Counter
from pathlib import Path

from campaign import table
from optimal import check
from u29_region import combine, nodes, productions, volume
from u30_oracle import decode
from u30_run import rows, STATUS
from u30_suffix import expand
from u31_check import collect, digest, ints
from u31_windows import Local
from u32_center import orient
from u32_check import astuple, encode, Engine, move_set
from u32_inputs import boundary
from u32_support import signature, support
from u33_inputs import A32, GROUPS, donors, windows, fresh, regression
from u33_walk import ARMS, BILL

RESULT = "group region panel n fresh score lower optimum count closed recovered sha256"


def run_check(r, arm, line, history, steps, scans, graph, best, count, factor):
    direct = line['arm']=='DIRECT'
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
          (i,reused,priced,r.size*priced,(r.size+1)**2+r.size if direct else 0), "physical overdraft")
    last = history[-1]
    work = int(line["total"])
    check(last["step"]==line["status"] and work==int(last["work"])<=factor*r.quota and
          work==int(history[-2]["work"])+sum(ints(line,"setup "+BILL+" return")), "invalid charge")
    directions = {0:r.above,**r.tips}
    bit = min(directions, key=lambda a: (sum(r.f.join(directions[a],v)[1] for v in directions.values()),a))
    check(int(line["direction"])==(bit if direct else 0) and len(graph)==int(line["nodes"]) and
          sum(t["edges"].count("/") for t in graph)==int(line["rules"]), "orientation or graph")
    if line["status"]=="refused":
        check(not graph and line["roots"]==line["signature"]=="-" and
              ints(line,"return visits clades whole")== (0,0,0,0),"published partial chart")
        grade(last,read,work,board.best)
        return
    check(line["status"]=="complete" and ints(line,"return verify")== (r.size*direct,r.size)
          and ints(last,STATUS)==(best,best,0,count,count), "bad family receipt")


def graft(w):
    # Reprice every resulting tree on the original columns. Compute the
    # invariant branches from raw leaf states only once per exterior.
    f = w.base.f
    def fixed(k):
        if len(k)==1:
            return f.leaves[k[0]],0
        return combine(f,fixed(k[1]),fixed(k[2]))
    arms = []
    k = w.base.tree
    while k[0]!=w.span:
        a,b = k[1:]
        if w.span&b[0]:
            a,b = b,a
        check(w.span&a[0]==w.span,"missing span")
        arms.append(fixed(b))
        k = a
    blocks = {1<<j:fixed(branch) for j,branch in enumerate(w.blocks)}
    def inside(t):
        return blocks[t[0]] if len(t)==1 else combine(f,inside(t[1]),inside(t[2]))
    def price(t):
        x = inside(t)
        for y in reversed(arms):
            x = combine(f,x,y)
        return combine(f,x,(f.leaves[0],0))[1]
    check(price(w.start)==w.full(w.start),"full scorer")
    return price


def certify(r,folder,best,count,known,arms,factor):
    book = rows(folder/"runs.tsv")
    check(tuple(z["arm"] for z in book)==arms and all(z["region"]==r.name for z in book),"arm rotation")
    stages,clock,scans,graph = [collect(folder/(k+".tsv"),lambda z:z["arm"])
                                for k in ("ledger","clocks","scans","dag")]
    check(stages.keys()==clock.keys()==set(arms) and scans.keys()<=set(arms)
          and graph.keys()<=set(arms) and all(z["region"]==r.name
          for log in (stages,clock,scans,graph) for lines in log.values() for z in lines),"arm history")
    done = 0
    prefix = None
    for line in book:
        arm = line["arm"]
        steps = clock[arm]
        if arm!="BOTH":
            state = [tuple(z.values())[2:] for z in stages[arm][:-1]]
            check(prefix is None or prefix==state,"prefix drift")
            prefix = state
        if line["status"]=="complete":
            end = steps.pop()
            check(end["step"]=="support" and all(int(end[k])>=int(steps[-1][k])
                  for k in ("cpu_ns","wall_ns")),"frequency clock")
        run_check(r,"BOTH" if arm=="BOTH" else "PR",line,stages[arm],steps,scans[arm],graph[arm],
                  best,count,factor)
        if line["status"]!="complete":
            continue
        done += 1
        lines = tuple((*ints(row,"node mask count"),row["edges"]) for row in graph[arm])
        heads = line["roots"]
        ua = r.all+1
        clade,rule = support(lines,heads,ua)
        check(line["signature"]==signature(clade,rule) and ints(line,"visits clades whole")==
              (len(lines)+int(line["rules"])+r.size,len(clade),len(rule)),"support bill")
        if (lines,heads) not in known["graphs"]:
            out = {orient(t,ua) for t in expand(lines,heads,2*ua-1)}
            check(len(out)==count and ("trees" not in known or out==known["trees"]),"named sets")
            if "trees" not in known:
                check(all(r.price(t)==best for t in out),"wrong optimum")
                known["trees"] = out
                known["sha256"] = digest(out)
                known["freq"] = (Counter(k[0] for t in out for k in nodes(t)),
                                 Counter((x,y) for t in out for _,x,y in productions(t)))
            known["graphs"].add((lines,heads))
        check((clade,rule)==known["freq"] and decode(stages[arm][-1]["champion"],r.all)
              in known["trees"],"physical frequency or witness")
    return done


def verify(root,run,dest,group):
    f = run/group
    grants,tests = [],[]
    live = {"real":windows(root),"donor":donors(root,grants),
            "random":fresh(),"regression":regression(root)}[group]
    cross = {(z["region"],z["suffix"]):z for z in rows(root/A32/"cross/u32-cross.tsv")
             if z["group"]=="challenge" and z["arm"]=="PR"}
    key = None
    for j,(raw,truth,original) in enumerate(zip(rows(f/"inputs.tsv"),rows(f/"oracle.tsv"),live,strict=True)):
        r = Local(raw)
        best,count = ints(truth,"optimum count")
        check(truth["region"]==r.name and int(truth["total"])==volume((r.all,))==int(raw["total"]) and
              ints(raw,"score lower quota")== (r.score,r.lower,r.quota) and
              r.lower<=best<=int(truth["cap"])<=r.score and 0<count<=int(truth["tested"]),"oracle")
        physical = group in ("real","donor")
        check(tuple(map(str,boundary(original) if physical else original))==tuple(raw.values()),"changed input")
        ident = (r.name.removesuffix("-shuffled"),r.above,tuple(r.tips.values()),r.offset,best,count)
        if ident!=key:
            known = {"graphs":set()}
            key = ident
        folder = f/r.name
        k = j%4
        done = certify(r,folder,best,count,known,ARMS[k:]+ARMS[:k],216)
        if not done:
            check(certify(r,run/"recovery"/r.name,best,count,known,("BLOCKS",),4096)==1,"no recovery")
        if group=="regression":
            for z in rows(folder/"runs.tsv"):
                if z["arm"] in ("CENTER","BLOCKS"):
                    ref = cross[r.name,z["arm"]]
                    check(all(z[k]==ref[k] for k in ("total","status","front","floor","exact")),"U32 regression")
        if physical and not j%2:
            price = graft(original)
            check(all(price(t)==best for t in known["trees"]),"graft mismatch")
        if physical and j%2:
            check(tests[-1][-1]==known["sha256"] and r.name==tests[-1][1]+"-shuffled","paired mismatch")
        tests.append((group,r.name,r.panel,r.size,int(original.fresh) if physical else "-",
                      r.score,r.lower,best,count,done,int(not done),known["sha256"]))
        print(group,r.name,count,done,flush=True)
    if group=="donor":
        check(len(grants)==12 and [tuple(map(str,x)) for x in grants]==
              [tuple(r.values()) for r in rows(run/"u33-conditions.tsv")],"changed grant")
    table(dest/("verified-"+group+".tsv"),RESULT,tests)


if __name__=="__main__":
    p = ArgumentParser(description=__doc__)
    for name in ("root","run","dest"):
        p.add_argument(name,type=Path)
    p.add_argument("groups",nargs="*")
    a = p.parse_args()
    for group in a.groups or GROUPS:
        verify(a.root,a.run,a.dest,group)
