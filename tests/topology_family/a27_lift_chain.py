"""Re-separate on the full pooled menu. Verify every cut again by direct integer additions."""
from argparse import ArgumentParser
from pathlib import Path
from a19_repack import check,table,records
from a19_repack_rows import parse_terms
from a25_lift import Ledger
from a25_lift_chain import Extended
from a25_modes_base import BASE,writer
from a25_modes_prices import groups,Model,audit
from a26_lift import MENU,line,validate
from a26_modes import PRICE,order
from a26_lift_chain import HEADER,BILL,TRIAL,RESULT,CAP,proposals
from a26_cover_min import ancestors
from a27_modes_base import current,ADDRESS
from a27_modes import seal

WAVES = 4


def run_chain(run,s,fit):
    check((run/"seal.sha256").read_text()==seal(run),"wrong initial menu")
    base = groups(run/"base.tsv",BASE)
    prices = groups(run/"prices.tsv",PRICE)
    menus = groups(run/"menu.tsv",MENU)
    def io(name,fields):
        path = run/(name+".tsv")
        return writer(path,fields) if fit else records(path,fields.split())
    work,offers,trial = io("chain-work",BILL),io("chain",HEADER),io("chain-prices",TRIAL)
    closed,results = [],[]
    for n in s.targets:
        addr = s.setup(n)
        init, = base[n]
        check(list(init.values())[:5]==list(map(str,addr)),"wrong source")
        if s.audit(init) or init["witness"]=="-":
            continue
        stages = [(1,menus[n])]
        first,levels = ancestors(s,stages,n)
        check(first==validate(n,Ledger(s,init),menus[n]),"incorrect initial menu")
        r = init
        if first:
            r, = (z for z in prices[n] if z["arm"]=="union")
            ids = tuple(range(len(first)))
            check(order(r["ids"])==ids,"incomplete first pool")
            if audit(s,first,ids,r)[0] or r["witness"]=="-":
                continue
            check(not any(int(z["strict"]) for z in prices[n]),"pool retained a strict subset")
        ext = Extended(s,first)
        for d in range(2,WAVES+1):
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
            stages.append((d,extra))
            levels += heights
            ids = tuple(range(len(cuts)))
            head = (*tag,0,len(ids))
            if fit:
                data = (*head,*Model(ext,cuts).solve(ids))
                trial.writerow(data)
                r = dict(zip(TRIAL.split(),data,strict=True))
            else:
                r = next(trial)
                check(list(r.values())[:7]==list(map(str,head)),"wrong depth control")
            strict,used = audit(ext,cuts,ids,r)
            purchased = [levels[j-ext.first] for j in parse_terms(r["packing"]) if j>=ext.first]
            results.append((n,d,0,len(ids),len(purchased)-len(used),len(used),
                            max(purchased,default=0),int(strict),int(r["witness"]!="-"),r["pivots"]))
            ext.extend(cuts,heights)
            print(n,d,len(cuts),max(heights),strict,flush=True)
            if strict:
                closed.append(s.k)
                break
            if r["witness"]=="-":
                break
        check(ancestors(s,stages,n)==(ext.cuts[len(s.cuts):],levels),"wrong derivation")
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
