"""Price sealed triple forecasts only after the signed queue has run."""
from argparse import ArgumentParser
from collections import defaultdict
from contextlib import contextmanager
import csv
from pathlib import Path
from types import SimpleNamespace
from a19_repack import ARCHIVES, check, pin, records, table
from a19_repack_branch import ledger
from a20_crossprice import Atlas
from a19_repack_rows import Bank, parse_terms
from a20_separate import UNIT
from a21_inputs import N, parents, predecessor
from a21_wave import LOCK
from a21_forecast_oracle import Domain, FIELDS, encode, decode, supports

METHODS = ("direct","primal","modes","shuffle")
BUDGETS = (8,32)
LOCK_FIELDS = "parent box piece path method rank event1 event2 event3"
CONTROL = "parent box piece path strict witness"


def key(r):
    return int(r["box"]),int(r["piece"]),r["path"]


def choose(pool, next_wave):
    """The one surviving child with most mass. Empty parents stay on the ledger."""
    selected = parents(pool)
    check(len(set(selected))==N,"parent set")
    by_parent = defaultdict(list)
    for k,item in next_wave.items():
        if k in pool:
            check(pool[k]==item,"changed unrefined address")
            if k in selected:
                by_parent[k].append(k)
        else:
            path,sep,ordinal = k[2].rpartition(".")
            ancestor = (*k[:2],path)
            check(sep and ordinal.isdecimal() and ancestor in selected,"orphan child")
            need,ban = pool[ancestor][:2]
            check(need <= item[0] and ban <= item[1],"missing inherited clade")
            by_parent[ancestor].append(k)
    winners, rows = {},[]
    for rank,k in enumerate(selected,1):
        choices = sorted(by_parent[k],key=lambda t:(-next_wave[t][2],t))
        if choices:
            child = winners[rank] = choices[0]
            m = next_wave[child][2]
            check((child!=k or len(choices)==1) and m>0,"nested child")
        total = sum(next_wave[t][2] for t in choices)
        check(total<=pool[k][2],"larger child group")
        rows.append((rank,*k,len(choices),choices[0][2] if choices else "-",
                     pool[k][2],total,m if choices else 0))
    outside = sum(v[2] for k,v in pool.items() if k not in selected)
    check(outside+sum(r[-2] for r in rows)==sum(v[2] for v in next_wave.values()),"missing exterior")
    return winners,rows


def menus(atlas, panel, lock):
    pin(lock,LOCK)
    result = {}
    seeds = parents(panel)
    for r in records(lock,LOCK_FIELDS.split()):
        n = int(r["parent"])
        m = r["method"]
        check(1<=n<=N and seeds[n-1]==key(r) and m in METHODS,"foreign forecast")
        x = tuple(r[f"event{i}"] for i in range(1,4))
        rank = int(r["rank"])
        if not rank:
            check(x==("-","-","-") and (n,m) not in result,"bad empty offer")
            result[n,m] = ()
            continue
        offers = result.setdefault((n,m),[])
        ids = tuple(map(int,x))
        check(isinstance(offers,list) and rank==len(offers)+1<=max(BUDGETS) and ids not in offers and
              ids==tuple(sorted(set(ids))) and set(ids)<=atlas.groups.keys(),"invalid offer")
        offers.append(ids)
    check(len(result)==N*len(METHODS),"missing menu")
    return result


@contextmanager
def stream(path, fit):
    if fit:
        with path.open("w",newline="") as handle:
            writer = csv.writer(handle,delimiter="\t",lineterminator="\n")
            writer.writerow(FIELDS.split())
            yield SimpleNamespace(fit=True,writer=writer)
    else:
        source = records(path,FIELDS.split())
        yield SimpleNamespace(fit=False,rows=source)
        check(next(source,None) is None,"unused prices")


def controls(atlas, next_wave, chosen, run, fit):
    result = {}
    lines = []
    with stream(run/"control-prices.tsv",fit) as out:
        for index,(parent,k) in enumerate(chosen.items(),1):
            domain = Domain(atlas,next_wave[k])
            strict,proof,r = domain.test(parent,k,"pairs",frozenset(),out)
            result[parent] = r
            lines.append((parent,*k,int(strict),r["witness"]))
            if index%8==0 or index==len(chosen):
                print("full pairs",index,"strict",sum(x[-2] for x in lines),flush=True)
    table(run/"control.tsv",CONTROL,lines)
    return result


def offer_status(domain, gap, ids):
    status = domain.classify(ids)
    check(status!="joined","sealed parent obstruction unexpectedly disappeared")
    deficit = UNIT - sum(gap[j] for j in ids)
    check(status=="shared" or deficit<=0,"invalid all-pairs witness")
    return status,deficit


def work(r):
    return tuple(int(r[name]) for name in ("rounds","pivots","comparisons","new_edges"))


def grade(atlas, next_wave, chosen, locked, reference, run, fit):
    """A feasible point proves failure of all satisfied subsets. A paid dual proves
    success of any superset of its used triples. Only these relations allow reuse."""
    records_aux,candidates,price_ids = [],[],[]
    excluded = set()
    with stream(run/"menu-prices.tsv",fit) as out:
        for index,(parent,k) in enumerate(chosen.items(),1):
            control = reference[parent]
            mass = next_wave[k][2]
            if control["strict"]=="1":
                excluded.add(k)
                records_aux.append((parent,*k,"pairs",0,0,0,0,0,0,1,"pairs",*work(control),mass))
                continue
            domain = Domain(atlas,next_wave[k])
            domain.pair_rows = decode(control["clauses"])
            gap = domain.gaps(parse_terms(control["witness"]))
            all_offers = {ids for m in METHODS for ids in locked[parent,m]}
            data = {ids:offer_status(domain,gap,ids) for ids in sorted(all_offers)}
            for ids,(kind,deficit) in data.items():
                candidates.append((parent,*k,*ids,kind,deficit))
            # The common union is purchased once. Individual arms can cite
            # this evidence only if the witness or actual paid support permits.
            certs = {"pairs":(False,gap,control)}
            solved = {}
            def decide(label, offers, sources):
                for source in sources:
                    if supports(certs[source],offers):
                        return source
                if offers in solved:
                    return solved[offers]
                certs[label] = domain.test(parent,k,label,offers,out)
                solved[offers] = label
                return label

            def evaluate(method,budget,ids,sources):
                offers = frozenset(q for q in ids if data[q][0]=="shared")
                live = sum(data[q][1]>0 for q in offers)
                label = method if method=="union" else f"{method}{budget}"
                source = decide(label,offers,sources)
                answer = certs[source]
                if answer[0]:
                    check(answer[1] and answer[1]<=offers,"unearned strict")
                    price_ids.append((parent,*k,label,source,len(answer[1]),encode(sorted(answer[1]))))
                else:
                    check(supports(answer,offers),"unearned failure")
                cost = work(answer[2]) if source==label else (0,0,0,0)
                records_aux.append((parent,*k,method,budget,len(ids),len(offers),live,
                                    sum(data[q][0]=="dead" for q in ids),
                                    sum(data[q][0]=="pair" for q in ids),int(answer[0]),source,*cost,mass))
                return source

            shared = evaluate("union",0,all_offers,["pairs"])
            if certs[shared][0]:
                excluded.add(k)
            for m in METHODS:
                sources = list(dict.fromkeys(["pairs",shared]))
                results = []
                for budget in reversed(BUDGETS):
                    source = evaluate(m,budget,locked[parent,m][:budget],sources)
                    results.append(certs[source][0])
                    sources.append(source)
                check(results==sorted(results,reverse=True) and max(results)<=certs[shared][0],
                      "nonmonotone family")
            if index%8==0 or index==len(chosen):
                print("graded",index,"total closed",len(excluded),flush=True)
    table(run/"excluded.tsv","box piece path",sorted(excluded))
    table(run/"cases.tsv","parent box piece path method budget offered shared violated dead pair "
          "strict reference solves pivots comparisons new_edges mass",records_aux)
    table(run/"candidates.tsv","parent box piece path i j k status deficit",candidates)
    table(run/"paid.tsv","parent box piece path arm reference size support",price_ids)


def main():
    parser = ArgumentParser(description=__doc__)
    parser.add_argument("run",type=Path)
    parser.add_argument("--data",type=Path,default=ARCHIVES)
    parser.add_argument("--fit",action="store_true")
    parser.add_argument("--reuse-control",action="store_true")
    args = parser.parse_args()
    base = args.run.parent
    panel = predecessor(args.data)
    atlas = Atlas(Bank(args.data))
    check(len(atlas.groups)==2578,"changed event menu")
    locked = menus(atlas,panel,base/"modes/lock.tsv")
    next_wave = ledger(base/"proof",10)
    chosen,rows = choose(panel,next_wave)
    table(args.run/"panel.tsv","parent box piece path children chosen incoming total mass",rows)
    reference = controls(atlas,next_wave,chosen,args.run,args.fit and not args.reuse_control)
    grade(atlas,next_wave,chosen,locked,reference,args.run,args.fit)


if __name__=="__main__":
    main()
