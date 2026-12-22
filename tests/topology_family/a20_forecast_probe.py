"""Fresh prospective transfer test on siblings outside the next mass queue."""
import argparse
from collections import defaultdict
from pathlib import Path
from a19_repack import ARCHIVES, check, masks, table
from a19_repack_rows import Bank
from a19_repack_branch import Queue, ledger
from a19_repack_fit import Fit
from a20_forecast import A19, combine, forecast, options_by_site


def held(a19):
    source = ledger(a19 / "preserve",7)
    rest = sorted(source,key=lambda x:(-source[x][2],x))[96:]
    roots = {}
    for key in rest:
        roots.setdefault(key[:2],key)
    check(len(roots)==49,"changed sister population")
    return {k:source[k] for k in roots.values()}


def queries(bank, need, ban):
    ok = options_by_site(bank,need,ban)
    singles = {i:frozenset.intersection(*s) for i,s in ok.items() if s}
    candidates = defaultdict(set)
    for i,j in bank.pair_id:
        if not (ok[i] and ok[j]):
            continue
        joint = combine(ok[i],ok[j])
        if joint:
            for x in frozenset.intersection(*joint) - singles[i] - singles[j]:
                candidates[x].add((i,j))
    # Do not deliberately activate a pair involving the known positive site.
    order = [x for x in sorted(candidates,key=lambda x:(-len(candidates[x]),x))
             if all(335 not in q for q in candidates[x])][:12]
    for x in order:
        yield "single",frozenset([x])
    for n in range(2,len(order)+1):
        yield "bundle",frozenset(order[:n])


def plan(bank,run,a19,refit):
    panel = held(a19)
    forecast(bank,run,a19,"probe",panel,len(panel),refit)
    work = [(*key,q,masks(t)) for key,(a,b,_,_) in panel.items() for q,t in queries(bank,a,b)]
    table(run/"plan-probe.tsv","box piece path question absent",work)
    print("locked fresh test",len(panel),len(work),flush=True)


def acquire(bank,run,a19):
    panel = held(a19)
    queue = Queue(bank,run,Fit(bank,"trees"),"probe")
    for step,(key,(need,ban,_,_)) in enumerate(panel.items(),1):
        for question,no in queries(bank,need,ban):
            queue.trial(key,(need,ban),question,frozenset(),no)
        if step%10==0:
            print("probed",step,queue.calls,flush=True)
    queue.out.close()


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("out",type=Path)
    p.add_argument("--data",type=Path,default=ARCHIVES)
    p.add_argument("--acquire",action="store_true")
    p.add_argument("--refit",action="store_true")
    args = p.parse_args()
    if args.acquire:
        acquire(Bank(args.data),args.out,args.data/A19)
    else:
        plan(Bank(args.data),args.out,args.data/A19,args.refit)
