"""Run U33 locally from unsolved inputs. No oracle access or free prefix reuse."""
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
from u32_center import Center, orient
from u32_blocks import Screened
from u32_support import support, signature
from u30_run import rows, STATUS
from u30_suffix import Refusal, trace
from u30_walk import Engine
from u31_spr import regrafts
from u31_windows import Local
from u33_inputs import LOCK

ARMS = ("DIRECT","CENTER","BLOCKS","BOTH")
BILL = "outside floor context screen products checks front unions probes exact verify"
KEY = "region arm"
STAGE = KEY+" step work "+STATUS+" champion"
TRIAL = KEY+" step origin start before fan hits fresh best best_price continued"
TIMER = KEY+" step cpu_ns wall_ns"
HEAD = (KEY+" direction physical partitions restricted verify_prefix scans repeats priced extra setup "+
        BILL+" return total omitted status nodes rules roots visits clades whole signature")


def attempt(original, policy, factor=216):
    arm = "BOTH" if policy=="BOTH" else "PR"
    cpu, wall = process_time_ns(), perf_counter_ns()
    name = original.name
    head = (name,policy)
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
    budget = factor*r.quota

    def save(step, work, state, tree):
        ledger.append((*head,step,work,*astuple(state),encode(tree)))
        times.append((*head,step,process_time_ns()-cpu,perf_counter_ns()-wall))

    prefix = "P" if arm=="PR" else "PBGP"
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
    paths = {"new":(board.score,board.best)}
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

    bit = setup = returned = 0
    prefix_bill = e.meter.total()+extra
    witness = board.best
    if policy=="DIRECT":
        directions = {0:r.above, **r.tips}
        _,bit = min((sum(r.f.join(x,y)[1] for y in directions.values()), b)
                    for b,x in directions.items())
        view = copy(original)
        view.tips = original.tips.copy()
        if bit:
            view.tips[bit],view.above = original.above,original.tips[bit]
        setup = len(directions)**2+n
        check(view.price(exchange(witness,bit))==state.score,"direction")
        chart = Screen(view,state.score,budget-prefix_bill-setup-n)
    else:
        check(policy in ARMS,"unknown policy")
        cls = Center if policy=="CENTER" else Screened
        chart = cls(original,state.score,budget-prefix_bill)
    status,lines,heads = "refused",[],"-"
    try:
        if policy=="DIRECT":
            roster,score,first = chart.solve([(r.all,)])
            answer = exchange(first,bit)
            count = sum(x.count for x in roster)
            check(original.price(answer)==score,"inverse")
            returned = n
            lines,heads = lift(*trace(roster),r.all+1,bit)
        else:
            root, = chart.solve_center()
            score,count = root.cost,root.count
            # The centroid methods verified this lexically first derivation
            # on return. Unfold it for the ledger without a second score.
            def first_tree(c):
                from u29_region import pair
                return pair(*map(first_tree,c.edges[0])) if c.edges else (c.mask,)
            answer = orient(first_tree(root),chart.ua)
            lines,heads = trace([root])
        check(state.lower<=score<=state.score and 1<=count<=state.upper
              and (score<state.score or count>=state.known),"wrong closure")
        witness,state = answer,Reading(score,score,0,count,count)
        status = "complete"
    except Refusal:
        pass
    total = prefix_bill+setup+chart.meter.total()+returned
    check(total<=budget and set(chart.meter)<=set(BILL.split()),"bill")
    save(status,total,state,witness)
    visits,nclades,nrules,stamp = 0,0,0,"-"
    rules = sum(v[3].count("/") for v in lines)
    if lines:
        clade,rule = support(lines,heads,r.all+1)
        visits = len(lines)+rules+n
        nclades,nrules = len(clade),len(rule)
        times.append((*head,"support",process_time_ns()-cpu,perf_counter_ns()-wall))
        stamp = signature(clade,rule)
    entry = (*head,bit,*(e.meter[k] for k in ("physical","proof","chart","verify")),
             len(scans),repeats,len(prior)-charged,extra,setup,*(chart.meter[k] for k in BILL.split()),
             returned,total,getattr(chart,"omitted",0),status,len(lines),rules,heads,visits,nclades,nrules,stamp)
    return entry,ledger,times,scans,[(*head,*line) for line in lines]


def lift(lines,heads,ua,bit):
    """Replace the exchanged bit by UA. Add the common artificial root."""
    def restore(m):
        return m^bit^ua if m&bit else m
    dag = [(j,restore(m),n,edges) for j,m,n,edges in lines]
    leaf = len(dag)+1
    dag.append((leaf,bit or ua,1,"-"))
    roots = list(map(int,heads.split(",")))
    dag.append((leaf+1,2*ua-1,sum(lines[j-1][2] for j in roots),
                ",".join(f"{j}/{leaf}" for j in roots)))
    return dag,str(leaf+1)


def save_case(dest,results):
    dest.mkdir()
    for (name,fields),groups in zip((("runs",HEAD),("ledger",STAGE),("clocks",TIMER),
                                    ("scans",TRIAL),("dag",KEY+" node mask count edges")),
                                   zip(*results,strict=True),strict=True):
        table(dest/(name+".tsv"),fields,groups if name=="runs" else (x for block in groups for x in block))


def run(folder,start,stop):
    check(sha256((folder.parent/"registered.txt").read_bytes()).hexdigest()==LOCK,"unregistered input")
    for i,raw in enumerate(rows(folder/"inputs.tsv")):
        if i<start or i>=stop:
            continue
        r = Local(raw)
        j = i%len(ARMS)
        output = []
        for arm in ARMS[j:]+ARMS[:j]:
            answer = attempt(r,arm)
            output.append(answer)
            print(r.name,arm,answer[0][-10],answer[0][-8],answer[1][-1][4],flush=True)
        save_case(folder/r.name,output)


if __name__=="__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("folder",type=Path)
    p.add_argument("--start",type=int,default=0)
    p.add_argument("--stop",type=int,default=100000)
    a = p.parse_args()
    run(a.folder,a.start,a.stop)
