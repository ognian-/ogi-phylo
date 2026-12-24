"""Protocol-locked U34 boundaries. Use no information about a subsequent grant."""
from argparse import ArgumentParser
from copy import copy
from hashlib import sha256
from pathlib import Path
from random import Random

from campaign import table
from optimal import check
from u29_region import PUB, encode
from u30_run import rows
from u30_window import Source
from u31_windows import HEAD, shuffle
from u32_inputs import A30, boundary, synthetic, windows as previous

A33 = "larch3-A33-B33.E0k2xWC6"
LOCK = "6639e87f427984914a58740e8c9bde52865beb24554501700f407356572b20d6"
GROUPS = ("real","donor","random","regression")
STATE = "state grammar held inherited payment version bank pending room price count"
GRANT = "region group lane trial ordinal source rank input "+STATE


def pair(base,name,n,panel,used):
    w = min(base.candidates(n),key=lambda v:(v.span in used,v.lower,v.span))
    w.name,w.panel,w.fresh = name,panel,int(w.span not in used)
    used.add(w.span)
    w.compact()
    check(w.full(w.start)==w.score,"wrong natural score")
    yield w
    other = copy(w)
    other.name,other.panel = name+"-shuffled",panel+"-shuffled"
    other.start = shuffle(n,"U34/"+name+"/start")
    other.score = other.price(other.start)
    check(other.full(other.start)==other.score,"wrong physical shuffle")
    yield other


def windows(root):
    past = rows(PUB/"A29-B29/u29-windows.tsv")+rows(root/A30/"unified/walk/inputs.tsv")
    from u31_windows import real
    prior = {w.name:w.span for w in real(root) if w.panel=="natural"}
    spans = {z["region"]:int(z["spans"],16) for z in rows(root/A33/"unified/real/inputs.tsv")}
    for w in previous(root):
        if w.panel!="real":
            continue
        case,start = w.name.split("-")
        used = {sum(int(m,16) for m in r["blocks"].split(",")) for r in past
                if (r["case"],r["start"])==(case,start)}
        used.update((w.span,prior[w.name],spans[w.name]))
        check(len(used)==7,"span history")
        yield from pair(w.base,w.name,12,"real",used)


def donors(root,receipts):
    old = root/A33/"temporal/live"
    frozen = sorted(rows(old/"t33-seconds.tsv"),key=lambda z:int(z["ordinal"]))
    states = rows(old/"states.tsv")
    repairs = {z["state"]:z for z in states if z["stage"]=="repair"}
    grants = {(z["parent"],z["ordinal"]):z for z in states if z["stage"]=="grant2"}
    seen = {z["source"] for j in (32,33) for z in rows(PUB/f"A{j}-B{j}/u{j}-conditions.tsv")}
    used = set()
    for g,b in ((str(j),str(k)) for j in range(8) for k in range(2)):
        folder = old/f"fresh-{g}-{b}"
        sources = {z["source"]:z for z in rows(folder/"donors.tsv")}
        for z in frozen:
            state = repairs[z["parent"]]
            if (state["panel"],state["group"],state["lane"])!=("fresh",g,b):
                continue
            src = z["source"]
            if src in seen:
                continue
            seen.add(src)
            grant = grants[z["parent"],z["ordinal"]]
            base = Source(folder/"donor"/src/"start.pb",int(state["price"]))
            check(grant["source"]==src and grant["rank"]==z["rank"] and z["trial"]==state["trial"]
                  and z["count"]==state["count"] and grant["source_price"]==state["price"]==sources[src]["price"]
                  and base.pin==sources[src]["start_pb"],"donor receipt")
            name = f"donor-{g}-{b}"
            receipts.append((name,g,b,z["trial"],z["ordinal"],src,z["rank"],base.pin,
                             *(state[k] for k in STATE.split())))
            yield from pair(base,name,11,"donor",used)
            if len(receipts)==12:
                return
            break
    check(False,"insufficient second grants")


def fresh():
    for n in (10,11,12):
        for width,k in ((8,2),(12,3),(16,4),(20,4)):
            for j in range(3):
                name = f"new-{n}-{width}-{j}"
                rng = Random("U34/"+name)
                a,*tips = ["".join(rng.choice("ACGT"[:k]) for _ in range(width)) for _ in range(n+1)]
                yield synthetic(name,"random",a,tips,encode(shuffle(n,"U34/"+name+"/start")))


def regression(root):
    old = root/A33/"unified"
    failed = {z["region"] for z in rows(old/"u33-cover.tsv") if z["group"]=="random" and z["fits"]=="0"}
    check(len(failed)==7,"regression drift")
    for group in ("random","regression"):
        for z in rows(old/group/"inputs.tsv"):
            if group=="regression" or z["region"] in failed:
                z["panel"] = "regression"
                yield tuple(z[k] for k in HEAD.split())
    for name,z in {z["region"]:z for z in rows(old/"u33-shrink.tsv")}.items():
        yield synthetic(name+"-minimal","regression",z["ua"],z["words"].split(","),z["start"])


def prepare(root,dest):
    check(sha256((dest/"registered.txt").read_bytes()).hexdigest()==LOCK,"unregistered inputs")
    receipts = []
    for group,data,n in zip(GROUPS,(map(boundary,windows(root)),map(boundary,donors(root,receipts)),
                                    fresh(),regression(root)),(24,24,36,11),strict=True):
        folder = dest/group
        folder.mkdir()
        table(folder/"inputs.tsv",HEAD,data)
        check(len(rows(folder/"inputs.tsv"))==n,"input panel")
        print(group,n,flush=True)
    table(dest/"u34-conditions.tsv",GRANT,receipts)


if __name__=="__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("root",type=Path)
    p.add_argument("dest",type=Path)
    a = p.parse_args()
    prepare(a.root,a.dest)
