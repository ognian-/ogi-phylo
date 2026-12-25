"""Post-selection interventions. No optimum, target features or band in the policy."""
from argparse import ArgumentParser
from hashlib import sha256
from heapq import heappop, heappush
from pathlib import Path
from campaign import table
from optimal import check
from u29_region import encode, productions
from u30_oracle import decode
from u30_run import rows
from u30_suffix import expand
from u31_spr import regrafts
from u31_windows import Local
from u32_center import orient
from u32_check import move_set
from u34_walk import attempt
from u35_band import CASE, original
from u35_inputs import A34
from u35_walk import solve

KEY="origin allowance policy"


def search(r,allowance,policy):
    prices,fee,champion,_,scans=attempt(r,"PR-cover",None)
    expanded={decode(v[4],r.all) for v in scans}
    heap=[]
    reference=set()
    priority="blind"
    reads=0
    log=[]
    def offer(t):
        nonlocal reads
        x=0
        if priority!="blind":
            f=productions(t)
            keys={m for m,a,b in f if m!=r.all} if priority=="clade" else set(f)
            reads+=len(keys)
            x=len(keys&reference)
        draw=sha256(f"U34/follow/{r.name}/{encode(t)}".encode()).digest()
        heappush(heap,(prices[t],x,draw,t))
    def fill():
        heap.clear()
        for t in prices.keys()-expanded:
            offer(t)
    fill()
    def run(limit,threshold):
        nonlocal champion
        while heap:
            cost,x,_,seed=heap[0]
            candidates=regrafts(seed)
            fresh=candidates-prices.keys()
            if r.size*(len(prices)+len(fresh))>limit:
                break
            heappop(heap)
            expanded.add(seed)
            for t in sorted(fresh):
                prices[t]=r.price(t)
                if (prices[t],t)<(prices[champion],champion):
                    champion=t
                offer(t)
            log.append((len(log),encode(seed),cost,x,len(candidates),len(fresh),
                        len(prices)*r.size,encode(champion),prices[champion]))
            if threshold is not None and prices[champion]<threshold:
                break
    run(fee+allowance*r.quota,None)
    entry,seed=prices[champion],encode(champion)
    paid=r.size*len(prices)
    if policy!="blind":
        priority=policy
        f=productions(champion)
        reference={m for m,a,b in f if m!=r.all} if policy=="clade" else set(f)
        fill()
    run(108*r.quota,entry)
    return (entry,seed,paid,prices[champion],encode(champion),len(prices)*r.size,reads),log


def grade(r,logs,report):
    from u35_check import prefix
    prices,seed,scans=prefix(r)
    for k,name,value,priority,fan,fresh,total,tree,cost in logs:
        x=decode(name,r.all)
        choices=move_set(x)
        unseen=choices-prices.keys()
        check((prices[x],len(choices),len(unseen))==(value,fan,fresh),"wrong neighborhood")
        for t in unseen:
            prices[t]=r.price(t)
            if (prices[t],t)<(prices[seed],seed):
                seed=t
        check((encode(seed),prices[seed],len(prices)*r.size)==(tree,cost,total),"paid history")
    check(report[3:6]==(prices[seed],encode(seed),len(prices)*r.size),"continuation mismatch")


def finish(root,r,price,paid,strict):
    z,c,lines,_=solve(root,r,9,price,216*r.quota-paid,strict)
    if lines:
        names={orient(t,r.all+1) for t in expand(lines,str(len(lines)),2*r.all+1)}
        check(len(names)==z["count"] and all(r.price(t)==z["price"] for t in names),"incorrect family")
    return (int(strict),paid+c,z["proof_fee"],z["empty"],int(bool(lines) or z["empty"]),
            z["price"] if lines else price,z["count"])


def run(data,root,dest,audit):
    old=Local(original(data))
    result,details,prices=[],[],[]
    for allowance,book in ((18,"u34-follow"),(54,"u34-long")):
        for policy in ("blind","clade","rule"):
            key="U34",allowance,policy
            report,log=search(old,allowance,policy)
            ref=next(z for z in rows(data/A34/f"unified/{book}.tsv") if z["region"]==CASE and z["queue"]=="refund")
            check(report[:3]==(int(ref["cap"]),ref["tree"],int(ref["extra"])+int(ref["fee"])),"starting history")
            if audit:
                grade(old,log,report)
            details.extend((*key,*v) for v in log)
            for strict in (False,True):
                row=(*key,*report,*finish(root,old,report[3],report[5],strict))
                result.append(row)
                print(*row,flush=True)
    # The fresh case has the same ID under a different generator. Never
    # transfer the U34 table, label or tree to the new physical problem.
    fresh=Local(next(z for z in rows(root/"random/inputs.tsv") if z["region"]==CASE))
    check(old.tips!=fresh.tips,"case collision")
    pr,=rows(root/"random"/CASE/"select/runs.tsv")
    for policy in ("select","follow","restart"):
        z,=rows(root/"random"/CASE/policy/"runs.tsv")
        seed=z["seed"]
        cap=int(z["cap"])
        charged=int(z["prefix"])+int(z["extra"])
        check(fresh.price(decode(seed,fresh.all))==cap,"prefix")
        for strict in (False,True):
            row=("U35",0 if policy=="select" else 18,policy,int(z["entry"]),pr["seed"],int(z["prefix"]),cap,seed,
                 charged,0,*finish(root,fresh,cap,charged,strict))
            result.append(row)
            print(*row,flush=True)
    for regime,r in (("U34",old),("U35",fresh)):
        label=next(z for z in rows((data/A34/"unified" if regime=="U34" else root)/"random/oracle.tsv")
                   if z["region"]==CASE)
        best,count=int(label["optimum"]),int(label["count"])
        for z in result:
            if z[0]==regime and z[-3]:
                check(z[-2]==best and z[-1] in (0,count),"unwarranted proof")
        for cap in range(best,best+3):
            meta,c,lines,_=solve(root,r,9,cap,4096*r.quota)
            check((meta["price"],meta["count"])==(best,count),"wrong diagnostic")
            prices.append((regime,cap,best,count,c,216*r.quota,int(c<=216*r.quota)))
    table(dest/"u35-interventions.tsv",KEY+" entry origin_tree prefix cap seed paid reads strict total proof_fee empty proven score count",result)
    table(dest/"u35-intervention-path.tsv",KEY+" step seed price priority fan fresh paid best score",details)
    table(dest/"u35-cap-cost.tsv","origin cap optimum winners chart ceiling fits",prices)


if __name__=="__main__":
    p=ArgumentParser(description=__doc__)
    for name in ("data","root","dest"):
        p.add_argument(name,type=Path)
    p.add_argument("--audit",action="store_true")
    a=p.parse_args()
    run(a.data,a.root,a.dest,a.audit)
