"""Run a U32 comparison without access to oracle answers or earlier walk scores."""
from argparse import ArgumentParser
from copy import copy
from dataclasses import astuple
from hashlib import sha256
from pathlib import Path
from time import perf_counter_ns, process_time_ns

from campaign import table
from optimal import check
from u29_region import encode
from u29_walk import Reading
from u30_axis import exchange
from u30_filter import Screen
from u30_joint import BILL
from u30_run import rows, STATUS
from u30_suffix import Refusal, trace
from u30_walk import Engine
from u31_spr import regrafts
from u31_windows import Local
from u32_inputs import LOCK

ARMS = ("P", "PR", "PBGP", "PBGPR", "BOTH")
KEY = "region arm"
STAGE = KEY+" step work "+STATUS+" champion"
TRIAL = KEY+" step origin start before fan hits fresh best best_price continued"
TIMER = KEY+" step cpu_ns wall_ns"
HEAD = (KEY+" direction physical partitions restricted verify_prefix scans repeats priced extra setup "+
        BILL+" return total omitted status nodes rules roots")


def attempt(original, arm):
    cpu, wall = process_time_ns(), perf_counter_ns()
    name = original.name
    head = (name,arm)
    ledger, scans, times = [], [], []
    r = copy(original)
    visits = {}

    def price(t):
        value = original.price(t)
        visits[t] = value
        return value

    r.price = price
    e = Engine(r, False)
    board = e.boards["P"]
    n = r.size
    budget = 216*r.quota

    def save(step, work, state, tree):
        ledger.append((*head,step,work,*astuple(state),encode(tree)))
        times.append((*head,step,process_time_ns()-cpu,perf_counter_ns()-wall))

    prefix = "P" if arm in ("P","PR") else "PBGP"
    for j,op in enumerate(prefix):
        _,state = e.execute(op)
        if not j:
            old = (board.score,board.best)
        save(prefix[:j+1],e.meter.total(),state,board.best)
    # P fans are charged by physical name. Proof domains, restricted
    # grammar joins and independent validation calls retain separate bills.
    prior = {t:visits[t] for t in e.seen}
    check(len(prior)*n == e.meter["physical"],"duplicate physical price")
    charged = len(prior)
    extra = repeats = 0
    paths = {}
    if arm in ("PR","PBGPR","BOTH"):
        paths["new"] = (board.score,board.best)
        if arm == "BOTH" and old[1]!=board.best:
            paths["old"] = old
    for turn in range(1,4):
        later = {}
        expanded = set()
        for origin,(before,seed) in paths.items():
            if state.lower == board.score or seed in expanded:
                continue
            expanded.add(seed)
            candidates = regrafts(seed)
            fresh = candidates-prior.keys()
            debit = len(fresh)*n
            check(e.meter.total()+extra+debit <= budget, "scan overdraft")
            for t in sorted(fresh):
                prior[t] = original.price(t)
                board.admit(t,prior[t])
            extra += debit
            repeats += len(candidates)-len(fresh)
            # Even a price seen in the other history can advance this path.
            value,target = min((prior[t],t) for t in candidates)
            if value < before:
                later[origin] = value,target
            step = f"{origin}{turn}"
            scans.append((*head,step,origin,encode(seed),before,len(candidates),
                          len(candidates)-len(fresh),len(fresh),encode(target),value,int(value<before)))
            state = e.read()
            save(step,e.meter.total()+extra,state,board.best)
        paths = later

    directions = {0:r.above, **r.tips}
    _,bit = min((sum(r.f.join(x,y)[1] for y in directions.values()), b)
                for b,x in directions.items())
    view = copy(original)
    view.tips = original.tips.copy()
    if bit:
        view.tips[bit],view.above = original.above,original.tips[bit]
    setup = len(directions)**2+n
    witness = board.best
    check(view.price(exchange(witness,bit)) == state.score, "bad transferred score")
    start = e.meter.total()+extra+setup
    check(start+n <= budget, "prefix overdraft")
    chart = Screen(view,state.score,budget-start-n)
    status,lines,heads,returned = "refused",[],"-",0
    try:
        roster,score,first = chart.solve([(r.all,)])
        answer = exchange(first,bit)
        count = sum(x.count for x in roster)
        check(original.price(answer) == score and state.lower <= score <= state.score
              and 1 <= count <= state.upper and (score < state.score or count >= state.known),
              "invalid chart return")
        lines,heads = trace(roster)
        witness,state = answer,Reading(score,score,0,count,count)
        status,returned = "complete",n
    except Refusal:
        pass
    total = start+chart.meter.total()+returned
    check(total <= budget, "total overdraft")
    save(status,total,state,witness)
    entry = (*head,bit,*(e.meter[k] for k in ("physical","proof","chart","verify")),
             len(scans),repeats,len(prior)-charged,extra,setup,*(chart.meter[k] for k in BILL.split()),
             returned,total,chart.omitted,status,len(lines),sum(v[3].count("/") for v in lines),heads)
    return entry,ledger,times,scans,[(*head,*line) for line in lines]


def run(folder):
    check(sha256((folder.parent/"registered.txt").read_bytes()).hexdigest()==LOCK,"unregistered input")
    cases = rows(folder/"inputs.tsv")
    report,ledger,timers,scans,graph = [],[],[],[],[]
    for i,raw in enumerate(cases):
        r = Local(raw)
        j = i%len(ARMS)
        for arm in ARMS[j:]+ARMS[:j]:
            entry,states,clocks,moves,dag = attempt(r,arm)
            report.append(entry)
            ledger.extend(states)
            timers.extend(clocks)
            scans.extend(moves)
            graph.extend(dag)
            print(r.name,arm,states[-2][4],*entry[-6:-3],states[-1][4],flush=True)

    for name,fields,data in (("runs",HEAD,report),("ledger",STAGE,ledger),("clocks",TIMER,timers),
                             ("scans",TRIAL,scans),("dag",KEY+" node mask count edges",graph)):
        table(folder/(name+".tsv"),fields,data)


if __name__ == "__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("folder",type=Path)
    run(p.parse_args().folder)
