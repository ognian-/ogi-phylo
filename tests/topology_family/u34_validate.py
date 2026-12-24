"""Grade the independent post-selection experiments and reprice the follow histories."""
from argparse import ArgumentParser
from collections import Counter
from hashlib import sha256
import heapq
from pathlib import Path

from campaign import table
from optimal import check
from u29_oracle import catalogue
from u29_region import encode, productions
from u30_oracle import decode
from u30_run import rows
from u31_check import ints, collect
from u32_check import move_set
from u34_cached import sources
from u34_steer import focus
from u34_walk import attempt, CHARGES


def audit_path(r,part,line):
    values,fee,champion,seed,scans = attempt(r,"PR-cover",None)
    expanded = {decode(z[4],r.all) for z in scans}
    guided = line["queue"]=="rule"
    check(ints(line,"fee entry")== (fee,values[champion]),"wrong paid prefix")
    extra = int(line["projection"])
    if guided:
        p,restrict,_ = focus(r,seed)
        cost = {t:p.price(t) for t in catalogue(6)}
        best = min(cost.values())
        freq = Counter((x,y) for t,c in cost.items() if c==best for _,x,y in productions(t))
        check(extra>0 and int(line["visits"])>0,"unpaid projection")
    else:
        check(extra==int(line["visits"])==0,"missing refund")

    def priority(t):
        score = sum(freq[x,y] for _,x,y in productions(restrict(t))) if guided else 0
        draw = sha256(f"U34/follow/{r.name}/{encode(t)}".encode()).digest()
        return values[t],-score,draw,t
    queue = [priority(t) for t in values if t not in expanded]
    heapq.heapify(queue)
    for i,z in enumerate(part):
        value,k,_,t = heapq.heappop(queue)
        fresh = move_set(t)
        fan = len(fresh)
        fresh.difference_update(values)
        extra += len(fresh)*r.size
        check(z["seed"]==encode(t) and ints(z,"round price priority fan fresh extra")==
              (i+1,value,-k,fan,len(fresh),extra),"bad SPR receipt")
        for tree in fresh:
            values[tree] = r.price(tree)
            heapq.heappush(queue,priority(tree))
            if (values[tree],tree)<(values[champion],champion):
                champion = tree
        check(values[champion]==int(z["cap"]) and encode(champion)==z["tree"],"wrong champion")
    check(not queue or extra+len(move_set(queue[0][-1])-values.keys())*r.size>18*r.quota,"early stop")
    check(ints(line,"extra rounds known cap priority_reads")== (extra,len(part),len(values),values[champion],
          5*(len(values)-len(expanded))*int(guided)) and extra<=18*r.quota and
          encode(champion)==line["tree"],"follow endpoint")


def audit(root,dest,deep):
    labels = {(z["group"],z["region"]):z for z in rows(root/"u34-verification.tsv")}
    labels.update({("minimal",z["region"]):z for z in rows(root/"u34-survivors.tsv")})
    names = {k:v.get("sha256") for k,v in labels.items() if v.get("sha256")}
    sig = {}
    stats = []
    for study in ("exterior","cached","nine","follow","restart"):
        for z in rows(root/("u34-"+study+".tsv")):
            name = z["region"]
            group = z.get("group","regression" if z.get("version")=="full" else "minimal")
            key = group,name
            truth = labels[key]
            if study=="exterior":
                prefix,depth,queue = "PR",z["rows"],"-"
                fee,spent = ints(z,"prefix spent")
            else:
                prefix = z.get("prefix","PR")
                depth = z.get("depth","8" if z.get("screen")=="eight" else "9" if study=="nine" else "0")
                queue = z.get("queue","restart" if study=="restart" else "-")
                fee = int(z["fee"])+int(z.get("extra","0"))
                spent = int(z.get("total",z.get("spent")))
            optimum,count = ints(truth,"optimum count")
            cap = int(z["cap"])
            fits = int(z["fits"])
            check(cap>=optimum and fee+sum(ints(z,CHARGES))==spent,"extension charges")
            if z["names"]!="-":
                check((int(z.get("price",z.get("optimum"))),int(z["count"]))==(optimum,count)
                      and fits==int(spent<=int(z["ceiling"])) and names.setdefault(key,z["names"])==z["names"]
                      and sig.setdefault(key,z["support"])==z["support"],"extension family")
            else:
                check(not fits and int(z["price"])==-1 and z["count"]=="0"
                      and z["support"]=="-" and spent<=int(z["ceiling"]),"partial extension")
            stats.append((study,group,name,prefix,queue,depth,cap,optimum,int(cap==optimum),fee,
                          spent,fits,count))
    check(len(stats)==87+204+23+92+52,"missing retrospective arm")
    compile_work = list(map(int,(root/"catalogue.bill").read_text().split()))
    catalogue = rows(root/"u34-catalogue.tsv")
    check(compile_work[0]==sum(int(z["patterns"]) for z in catalogue) and
          compile_work[2]==sum(int(z["bytes"]) for z in catalogue)==(root/"prices.bin").stat().st_size,
          "incomplete catalogue")
    table(dest/"u34-build.tsv","patterns scalar_joins bytes sha256",
          [(*compile_work[:3],(root/"prices.sha256").read_text().split()[0])])
    table(dest/"u34-build-time.tsv","cpu_ns wall_ns",[(root/"catalogue.log").read_text().split()])
    histories = collect(root/"u34-paths.tsv",lambda z:(z["group"],z["region"],z["queue"]))
    ledger = collect(root/"u34-follow.tsv",lambda z:(z["group"],z["region"],z["queue"]))
    check(len(ledger)==46 and ledger.keys()==histories.keys(),"follow coverage")
    for group,r,prefix,_,_,_ in sources(root):
        if prefix!="PR":
            continue
        for arm in ("rule","refund"):
            key = group,r.name,arm
            if key not in ledger:
                continue
            x,y = ledger.pop(key)
            check(x["depth"]=="8" and y["depth"]=="9" and tuple(x.values())[:15]==tuple(y.values())[:15],
                  "different paid endpoints")
            if deep:
                audit_path(r,histories[key],x)
            print(*key,flush=True)
    check(not ledger,"missing prefix")
    table(dest/"u34-diagnostics.tsv",
          "study group region prefix queue rows cap optimum correct fee spent fits count",stats)


if __name__=="__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("root",type=Path)
    p.add_argument("dest",type=Path)
    p.add_argument("--deep",action="store_true")
    a = p.parse_args()
    audit(a.root,a.dest,a.deep)
