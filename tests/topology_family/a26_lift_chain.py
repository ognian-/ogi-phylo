"""Re-separate on the surviving full pool twice. Derivations have depth at most three."""
from argparse import ArgumentParser
from pathlib import Path
from collections import Counter
from itertools import groupby

from a19_repack import check,table,records
from a19_repack_rows import parse_terms
from a20_separate import UNIT
from a25_lift import Ledger,eliminate,value
from a25_lift_chain import Extended
from a25_modes_base import BASE,writer
from a25_modes_prices import groups,Model,audit
from a26_lift import MENU,OFFER,line,validate
from a26_modes import PRICE,order,encode,seal
from a26_modes_base import current,WIDTH,ADDRESS

CAP = 768
MAX_DEPTH = 3
HEADER = "rank wave id donor template rhs body modulus multipliers violation depth"
BILL = "rank wave box piece path existing attempted selected derived previous_depth candidates"
TRIAL = "rank wave box piece path bound size pivots numerator denominator strict packing witness"
RESULT = "rank wave bound tried previous purchased max_positive strict feasible pivots"


def tilted(ledger):
    """Allow small positive residuals to be repaired by explicit unary terms.

    Within the second and third waves prioritize inequalities acquired at
    previous stages. The score selects pivots and cannot license a row.
    """
    s = ledger.s
    paid = s.c.paid
    small = {j-ledger.offset for j,f in ledger.faces.items() if j>=ledger.offset and f.slack<=UNIT//32}
    ids = [j for j,f in ledger.faces.items() if f.slack<UNIT and j-ledger.offset not in small]
    def priority(j):
        f = ledger.faces[j]
        child = s.first<=j<ledger.offset
        return (int(f.slack>64),not child,-f.price,f.slack,len(f.body),j)
    ids.sort(key=priority)
    for p in (2,3):
        rows = {}
        for j in ids:
            f = ledger.faces[j]
            rhs = f.rhs-sum(a*paid.get(i,0) for i,a in f.body if i in small)
            x,y = int(rhs%p==1),int(rhs%p==2)
            for i,a in f.body:
                if i not in small:
                    if a%p==1:
                        x |= 1<<i
                    elif a%p==2:
                        y |= 1<<i
            rows[j] = x,y
        for support in eliminate(p,rows,ids):
            if sum(t*ledger.faces[j].slack for j,t in support)>=(p-1)*UNIT:
                continue
            z = Counter()
            for j,t in support:
                for i,a in ledger.faces[j].body:
                    if i in small:
                        z[i] += t*a
            proof = (p,*support,*((ledger.offset+i,-c%p) for i,c in sorted(z.items()) if c%p))
            q = ledger.prove(proof,False)
            if value(q,ledger.point)<0:
                yield q,proof


def proposals(ledger,n,d):
    found = ledger.search(n+28000*d)
    for cut,proof in tilted(ledger):
        if cut not in found or len(proof)<len(found[cut]):
            found[cut] = proof
    def score(q):
        return (-(-value(q,ledger.point))**2/sum(a*a for i,a in q[0]),len(found[q]),q)
    keep = sorted(found,key=score)[:CAP] if len(found)>CAP else found
    return len(found),[(q,found[q]) for q in sorted(keep)]


def run_chain(run,s,fit):
    check((run/"seal.sha256").read_text()==seal(run),"wrong initial menu")
    base = groups(run/"base.tsv",BASE)
    prices = groups(run/"prices.tsv",PRICE)
    menus = groups(run/"menu.tsv",MENU)
    def io(name,fields):
        path = run/(name+".tsv")
        return writer(path,fields) if fit else records(path,fields.split())
    work = io("chain-work",BILL)
    offers = io("chain",HEADER)
    trial = io("chain-prices",TRIAL)
    closed = []
    results = []
    for n in range(1,WIDTH+1):
        addr = s.setup(n)
        init, = base[n]
        check(list(init.values())[:5]==list(map(str,addr)),"wrong source")
        if s.audit(init) or init["witness"]=="-":
            continue
        first = validate(n,Ledger(s,init),menus[n])
        if first:
            r, = (z for z in prices[n] if z["arm"]=="union")
            ids = tuple(range(len(first)))
            check(order(r["ids"])==ids,"incomplete first pool")
            if audit(s,first,ids,r)[0] or r["witness"]=="-":
                continue
            check(not any(int(z["strict"]) for z in prices[n]),"pool retained a strict subset")
        else:
            r = init
        ext = Extended(s,first)
        for d in range(2,MAX_DEPTH+1):
            ledger = Ledger(ext,r)
            tag = (n,d,*s.k)
            if fit:
                count,chosen = proposals(ledger,n,d)
                extra = []
                for i,(q,proof) in enumerate(chosen):
                    row = line(n,i,0,-1,q,proof,ledger)
                    item = (n,d,*row[1:],ext.height(proof))
                    offers.writerow(item)
                    extra.append(dict(zip(HEADER.split(),map(str,item),strict=True)))
            else:
                log = next(work)
                count = int(log["attempted"])
                extra = [next(offers) for _ in range(int(log["selected"]))]
            cuts = validate(n,ledger,extra)
            heights = []
            for t in extra:
                proof = (int(t["modulus"]),*parse_terms(t["multipliers"]).items())
                h = ext.height(proof)
                check(int(t["wave"])==d and int(t["depth"])==h<=d,"wrong depth")
                heights.append(h)
            entry = (*tag,len(ext.depth),count,len(cuts),sum(h>1 for h in heights),
                     max(ext.depth,default=0),max(heights,default=0))
            check(len(cuts)==min(CAP,count),"wrong candidate budget")
            if fit:
                work.writerow(entry)
            else:
                check(list(log.values())==list(map(str,entry)),"wrong separation statistics")
            if not cuts:
                continue

            def solve(target,new,ids,bound,levels):
                head = (*tag,bound,len(ids))
                if fit:
                    data = (*head,*Model(target,new).solve(ids))
                    trial.writerow(data)
                    receipt = dict(zip(TRIAL.split(),data,strict=True))
                else:
                    receipt = next(trial)
                    check(list(receipt.values())[:7]==list(map(str,head)),"wrong depth control")
                strict,used = audit(target,new,ids,receipt)
                purchased = [levels[j-ext.first] for j in parse_terms(receipt["packing"]) if j>=ext.first]
                results.append((n,d,bound,len(ids),len(purchased)-len(used),len(used),
                                max(purchased,default=0),int(strict),int(receipt["witness"]!="-"),receipt["pivots"]))
                return receipt,strict

            levels = ext.depth+heights
            r,strict = solve(ext,cuts,tuple(range(len(cuts))),0,levels)
            print(n,d,len(cuts),max(heights),strict,flush=True)
            if strict:
                closed.append(s.k)
                # Reprice every available cut up to the cap, even those
                # generated late. Witnesses here certify necessity only
                # within this address's sampled library.
                all_lifts = ext.cuts[len(s.cuts):]+cuts
                for cap in range(1,max(levels)):
                    ids = tuple(j for j,h in enumerate(levels) if h<=cap)
                    solve(s,all_lifts,ids,cap,levels)
                break
            if r["witness"]=="-":
                break
            ext.extend(cuts,heights)
    if not fit:
        check(all(next(seq,None) is None for seq in (work,offers,trial)),"unused depth data")
    table(run/"chain-results.tsv",RESULT,results)
    table(run/"chain-excluded.tsv",ADDRESS,sorted(closed))


if __name__=="__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("run",type=Path)
    p.add_argument("data",type=Path)
    p.add_argument("--fit",action="store_true")
    a = p.parse_args()
    run_chain(a.run,current(a.run,a.data),a.fit)
