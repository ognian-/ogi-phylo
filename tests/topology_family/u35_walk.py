"""Independent paid PR transactions. Read only the unresolved boundary."""
from argparse import ArgumentParser
from hashlib import sha256
from heapq import heappush, heappop
import os
from pathlib import Path
import resource
import subprocess
import sys
from time import perf_counter_ns

from campaign import table
from optimal import check
from u29_region import encode, pair
from u30_oracle import decode
from u30_run import rows
from u31_spr import regrafts
from u31_windows import Local, shuffle
from u32_center import orient
from u32_support import support, signature
from u34_nine import BILL
from u34_project import EXTRA
from u34_walk import TRIPLES, CHARGES, SCALAR, CLOCKS, eligible, attempt, cpu_total
from u35_inputs import GROUPS, LOCK

ARMS = ("plain","cover","eight","select","strict","follow","restart")
AMBIG = "amb_rows amb_columns options possible tested comparisons_masks packed consulted charged pruned"
WORK = CHARGES+" "+SCALAR+" "+AMBIG+" empty proof_fee"
KEY = "group region arm"
NATIVE = WORK+" "+EXTRA+" "+BILL
RECEIPTS = {
    "runs": KEY+" n width eligible depth quota initial floor entry prefix dictionary steps new_prices extra cap seed spent score proven complete count witness visits clades rules signature",
    "costs": KEY+" "+NATIVE,
    "time": KEY+" prefix_cpu prefix_wall search_cpu search_wall "+CLOCKS+
            " native_rss cpu wall support_cpu support_wall python_rss",
    "dag": KEY+" node mask count edges",
    "moves": KEY+" draw scan seed price fan repeated fresh stop extra champion best"
}


def sequence(group,i):
    arms = ARMS+(() if group=="random" else ("ambiguous",))
    k = i%len(arms)
    return arms[k:]+arms[:k]


def depth(r,arm):
    if arm=="ambiguous":
        return 1
    if arm=="plain" or not eligible(r):
        return 0
    if arm=="cover":
        return 2
    return 9 if arm!="eight" and r.size==12 and r.width==20 else 8


def continuation(r,arm,paid,best,scans,neighbors=regrafts):
    """Charge each new physical name once within this one paid history."""
    logs = []
    limit = 18*r.quota
    initial = len(paid)
    cost = 0

    def buy(t):
        nonlocal cost,best
        if t not in paid:
            cost += r.size
            paid[t] = r.price(t)
        if (paid[t],t)<(paid[best],best):
            best = t

    def expand(t,j,k):
        group = neighbors(t)
        fresh = group-paid.keys()
        refuse = cost+len(fresh)*r.size>limit
        if not refuse:
            for x in fresh:
                buy(x)
        logs.append((j,k,encode(t),paid[t],len(group),len(group)-len(fresh),len(fresh),
                     int(refuse),cost,encode(best),paid[best]))
        return None if refuse else (group,fresh)

    if arm=="follow":
        expanded = {decode(z[4],r.all) for z in scans}
        heap = []
        def offer(t):
            draw = sha256(f"U35/follow/{r.name}/{encode(t)}".encode()).digest()
            heappush(heap,(paid[t],draw,t))
        for t in paid.keys()-expanded:
            offer(t)
        while heap:
            both = expand(heappop(heap)[-1],0,len(logs))
            if both is None:
                break
            for t in both[1]:
                offer(t)
    if arm=="restart":
        j = 0
        stop = False
        while not stop and cost+r.size<=limit:
            t = shuffle(r.size,f"U35/restart/{r.name}/{j}")
            buy(t)
            k = 0
            while True:
                both = expand(t,j,k)
                if both is None:
                    stop = True
                    break
                x = min(both[0],key=lambda v:(paid[v],v))
                if paid[x]>=paid[t]:
                    break
                k += 1
                t = x
            j += 1
    check(cost==(len(paid)-initial)*r.size<=limit and paid[best]==min(paid.values()),"paid continuation")
    return best,cost,logs


def solve(root,r,mode,cap,budget,strict=False):
    check(budget>=0 and cap>=r.offset,"overdraft")
    cols = " ".join(format(p,f"0{r.width}x") for p in (*r.tips.values(),r.above))
    request = f"{r.size} {r.width} {mode} {cap-r.offset} {budget} {int(strict)} {cols}\n"
    child = subprocess.run([root/"solver",TRIPLES],input=request,capture_output=True,encoding="ascii",
                           env={**os.environ,"U34_CATALOG":str(root/"prices.bin")})
    check(child.returncode==0,child.stderr)
    head,*body = child.stdout.splitlines()
    info = dict(zip(("price count "+WORK+" rss "+CLOCKS).split(),map(int,head.split()),strict=True))
    other = child.stderr.splitlines()
    check(len(other)==int(mode==8) if mode!=9 else len(other)>=2,
          "extra receipt")
    for fields,values in ((EXTRA,other[0] if other else None),(BILL,other[1] if mode==9 else None)):
        info.update(zip(fields.split(),map(int,values.split()) if values else [0]*len(fields.split()),strict=True))
    check(info["joins"]==info["writes"]==0 and len(other[2:])==info["sets"],"missing table")
    lines = []
    for line in body:
        j,m,n,edges = line.split()
        lines.append((int(j),int(m),int(n),edges))
    charge = sum(info[k] for k in CHARGES.split())
    check(0<=info["proof_fee"]<=charge<=budget and bool(lines)==bool(info["count"])==(info["price"]>=0),
          "bad chart fee")
    check(strict or not (info["empty"] or info["proof_fee"]),"unauthorized proof")
    return info,charge,lines,other[2:]


def transaction(root,group,r,arm):
    cpu,wall = cpu_total(),perf_counter_ns()
    def elapsed():
        return cpu_total()-cpu,perf_counter_ns()-wall
    key = group,r.name,arm
    paid,fee,champion,_,scans = attempt(r,"PR-cover",None)
    entry,initial = paid[champion],len(paid)
    prefix_clock = elapsed()
    seed,extra,logs = continuation(r,arm,paid,champion,scans)
    cap = paid[seed]
    mode = depth(r,arm)
    search_clock = elapsed()
    meta,debit,lines,_ = solve(root,r,mode,cap,216*r.quota-fee-extra,arm=="strict")
    total = fee+extra+debit
    score,count,witness = cap,0,seed
    stamp = "-"
    visits = nc = nr = 0
    if lines:
        def first(j):
            _,mask,_,edges = lines[j-1]
            return (mask,) if edges=="-" else pair(*map(first,map(int,edges.split(",")[0].split("/"))))
        witness = orient(first(len(lines)),r.all+1)
        score,count = meta["price"]+r.offset,meta["count"]
    solved_clock = elapsed()
    if lines:
        clade,rule = support(lines,str(len(lines)),r.all+1)
        stamp = signature(clade,rule)
        visits = len(lines)+sum(x[3].count("/") for x in lines)+r.size
        nc,nr = len(clade),len(rule)
    end_clock = elapsed()
    proven = int(bool(lines) or meta["empty"] or score==r.lower)
    check(r.lower<=score<=cap<=entry and r.price(witness)==score,"not physical")
    check(not meta["empty"] or cap==score,"strict proof contradiction")
    observation = (*key,r.size,r.width,int(eligible(r)),mode,r.quota,r.score,r.lower,entry,fee,initial,len(logs),
                   len(paid)-initial,extra,cap,encode(seed),total,score,proven,int(bool(lines)),count,
                   encode(witness),visits,nc,nr,stamp)
    receipts = {
        "runs":[observation],
        "costs":[(*key,*(meta[k] for k in NATIVE.split()))],
        "time":[(*key,*prefix_clock,*search_clock,*(meta[k] for k in CLOCKS.split()),meta["rss"],
                 *solved_clock,*end_clock,resource.getrusage(resource.RUSAGE_SELF).ru_maxrss)],
        "dag":[(*key,*z) for z in lines],
        "moves":[(*key,*z) for z in logs]
    }
    folder = root/group/r.name/arm
    folder.mkdir(parents=True)
    for book,fields in RECEIPTS.items():
        table(folder/(book+".tsv"),fields,receipts[book])
    print(*key,entry,cap,total,score,count,flush=True)


def run(root,group,start,stop):
    check(sha256((root/"registered.txt").read_bytes()).hexdigest()==LOCK,"unlocked")
    for j,z in enumerate(rows(root/group/"inputs.tsv")):
        if start<=j<stop:
            for arm in sequence(group,j):
                # Empty price dictionary, heap and high water mark for each policy.
                sys.stdout.flush()
                pid=os.fork()
                if not pid:
                    try:
                        transaction(root,group,Local(z),arm)
                    except BaseException:
                        import traceback
                        traceback.print_exc()
                        os._exit(1)
                    os._exit(0)
                check(os.waitpid(pid,0)==(pid,0),"transaction aborted")


if __name__=="__main__":
    p=ArgumentParser(description=__doc__)
    p.add_argument("root",type=Path)
    p.add_argument("group",choices=GROUPS)
    p.add_argument("--start",type=int,default=0)
    p.add_argument("--stop",type=int,default=1000)
    a=p.parse_args()
    run(a.root,a.group,a.start,a.stop)
