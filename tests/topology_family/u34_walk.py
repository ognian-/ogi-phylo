"""Run U34 locally from unsolved inputs. No oracle access or free prefix reuse."""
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
from u32_center import orient
from u32_support import support, signature
from u30_run import rows, STATUS
from resource import getrusage, RUSAGE_CHILDREN
import subprocess
from u29_region import PUB, pair
from u30_walk import Engine
from u31_spr import regrafts
from u31_windows import Local
from u34_inputs import LOCK


BILL = "outside floor context screen products checks front unions probes exact verify"
KEY = "region arm"
STAGE = KEY+" step work "+STATUS+" champion"
TRIAL = KEY+" step origin start before fan hits fresh best best_price continued"
TIMER = KEY+" step cpu_ns wall_ns"
HEAD = (KEY+" direction physical partitions restricted verify_prefix scans repeats priced extra setup "+
        BILL+" return total omitted status nodes rules roots visits clades whole signature")


CHARGES = "outside floor products checks front unions probes exact verify"
SCALAR = ("soft_columns soft_probes soft_rows graph paths codes tests seeds propagate lookups reads "+
          "pairs triples decisions touches credits")
CLOCKS = "compile_cpu compile_wall fill_cpu fill_wall trace_cpu trace_wall"
NATIVE = "price count "+CHARGES+" "+SCALAR+" "+CLOCKS
METHODS = ("plain","pairs","cover")
TRIPLES = PUB/"A32-B32/s32-triples.tsv"


def cpu_total():
    child = getrusage(RUSAGE_CHILDREN)
    return process_time_ns()+round(1e9*(child.ru_utime+child.ru_stime))


def eligible(r):
    return r.width<=20 and all(c in "1248" for p in (r.above,*r.tips.values()) for c in format(p,"x"))


def policies(r,j):
    arms = [prefix+"-"+name for prefix in ("PR","BOTH")
            for name in (METHODS if eligible(r) else METHODS[:1])]+["SELECT"]
    k = j%len(arms)
    return tuple(arms[k:]+arms[:k])


def selected(r,p):
    prefix = "BOTH" if 2*(p-r.lower)>r.width else "PR"
    method = {11:"pairs",12:"cover"}.get(r.size,"plain") if eligible(r) and r.width>=12 else "plain"
    return prefix+"-"+method


def native(binary,r,method,cap,work):
    check(work>=0 and cap>=r.offset,"overdraft")
    cols = " ".join(format(p,f"0{r.width}x") for p in (*r.tips.values(),r.above))
    msg = f"{r.size} {r.width} {METHODS.index(method)} {cap-r.offset} {work} {cols}\n"
    result = subprocess.run([binary,TRIPLES],input=msg,stdout=subprocess.PIPE,check=True,encoding="ascii")
    header,*body = result.stdout.splitlines()
    fees = dict(zip(NATIVE.split(),map(int,header.split()),strict=True))
    check((fees["price"]==-1)==(not body) and bool(fees["count"])==bool(body),"partial trace")
    lines = []
    for line in body:
        j,m,n,edges = line.split()
        lines.append((int(j),int(m),int(n),edges))
    return fees,lines


def attempt(original,policy,binary,factor=216):
    route = policy
    arm,method = policy.split("-") if policy!="SELECT" else (None,None)
    cpu, wall = cpu_total(), perf_counter_ns()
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
        times.append((*head,step,cpu_total()-cpu,perf_counter_ns()-wall))

    for j,op in enumerate("PBGP"):
        _,state = e.execute(op)
        if not j:
            old = (board.score,board.best)
        save("PBGP"[:j+1],e.meter.total(),state,board.best)
        if not j and policy=="SELECT":
            route = selected(r,state.score)
            arm,method = route.split("-")
        if arm=="PR":
            break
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

    fee = e.meter.total()+extra
    if binary is None:
        check(policy=="PR-cover","unexpected prefix-only request")
        return prior,fee,board.best,old[1],scans
    meta,lines = native(binary,r,method,state.score,budget-fee)
    total = fee+sum(meta[k] for k in CHARGES.split())
    check(total<=budget,"limit")
    status,witness,heads = "refused",board.best,"-"
    if lines:
        def first(j):
            _,mask,_,edges = lines[j-1]
            return (mask,) if edges=="-" else pair(*map(first,map(int,edges.split(",")[0].split("/"))))
        price,count = meta["price"]+r.offset,meta["count"]
        check(state.lower<=price<=state.score and 0<count<=state.upper
              and (price<state.score or count>=state.known),"wrong closure")
        witness = orient(first(len(lines)),r.all+1)
        status,state,heads = "complete",Reading(price,price,0,count,count),str(len(lines))
    save(status,total,state,witness)
    visits,nclades,nrules,stamp = 0,0,0,"-"
    rules = sum(v[3].count("/") for v in lines)
    if lines:
        clade,rule = support(lines,heads,r.all+1)
        visits = len(lines)+rules+n
        nclades,nrules = len(clade),len(rule)
        stamp = signature(clade,rule)
        times.append((*head,"support",cpu_total()-cpu,perf_counter_ns()-wall))
    entry = (*head,0,*(e.meter[k] for k in ("physical","proof","chart","verify")),
             len(scans),repeats,len(prior)-charged,extra,0,*(meta.get(k,0) for k in BILL.split()),
             0,total,0,status,len(lines),rules,heads,visits,nclades,nrules,stamp)
    return entry,ledger,times,scans,[(*head,*line) for line in lines],(*head,route,*meta.values())


def save_case(dest,results):
    dest.mkdir()
    for (name,fields),groups in zip((("runs",HEAD),("ledger",STAGE),("clocks",TIMER),
                                    ("scans",TRIAL),("dag",KEY+" node mask count edges"),
                                    ("native",KEY+" route "+NATIVE)),
                                   zip(*results,strict=True),strict=True):
        table(dest/(name+".tsv"),fields,groups if name in ("runs","native") else (x for block in groups for x in block))


def run(folder,start,stop):
    check(sha256((folder.parent/"registered.txt").read_bytes()).hexdigest()==LOCK,"unregistered input")
    for i,raw in enumerate(rows(folder/"inputs.tsv")):
        if i<start or i>=stop:
            continue
        r = Local(raw)
        output = []
        for arm in policies(r,i):
            answer = attempt(r,arm,folder.parent/"native")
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
