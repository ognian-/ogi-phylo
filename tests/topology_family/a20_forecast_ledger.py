"""Generate signed cells from successful absence tests. Assumes complete trial replay."""
from collections import defaultdict
from a19_binary import independent
from a19_repack import check, parse, masks, records, table
from a19_repack_branch import CHILD, ledger


def signed(need, ban, rows):
    required = need.union(*(parse(r["absent"]) for r in rows if r["question"]=="single"))
    bundles = [parse(r["absent"]) for r in rows if r["question"]=="bundle"]
    best = min(bundles,key=len,default=None)
    check(best is None or all(best<=b for b in bundles),"probe nesting")
    if not best or not best.isdisjoint(required):
        yield required,ban
        return
    for t in sorted(best):
        yield required | {t},ban
        ban = ban | {t}


def ledger_probe(bank, run, source, panel, anchors):
    initial = ledger(source,8)
    current = dict(initial)
    wins = defaultdict(list)
    for r in records(run/"trials-probe.tsv"):
        if r["strict"]=="1":
            wins[int(r["box"]),int(r["piece"]),r["path"]].append(r)
    groups = []
    summary = []
    for key,domain in panel.items():
        check(current.pop(key)==domain,"not a common predecessor")
        need,ban,mass,_ = domain
        total = count = 0
        for i,(a,b) in enumerate(signed(need,ban,wins[key])):
            child = (*key[:2],f"{key[2]}@{i}")
            check(child not in current,"duplicate output")
            m,peak = bank.proof.size(a,b)
            check(independent(bank.proof.n,a,b)==m,"independent endpoint count")
            groups.append((*key,child[2],m,peak,masks(a-need),masks(b-ban)))
            if m:
                current[child] = (a,b,m,peak)
                total += m
                count += 1
        check(total==anchors[key]<=mass,"incorrect or wider cover")
        summary.append((*key,len(wins[key]),count,mass,total))
    table(run/"groups.tsv","box piece path child mass max_cells additions bans",groups)
    table(run/"probe-groups.tsv","box piece path strict children incoming mass",summary)
    table(run/"leaves-probe.tsv",CHILD,((*k,m,c,masks(a),masks(b)) for k,(a,b,m,c) in sorted(current.items())))
    check(ledger(run,"probe")==current,"incomplete signed ledger")
    def describe(data):
        return len(data),len(set(k[0] for k in data)),max(v[-1] for v in data.values()),sum(v[2] for v in data.values())
    start = describe(initial)
    end = describe(current)
    check(start[-1]-end[-1]==sum(v[2]-anchors[k] for k,v in panel.items()),"changed exterior")
    table(run/"d10-forecast-ledger.tsv","phase domains boxes retained_fraction max_cells mass",
          ((name,n,b,f"{m/start[-1]:.12g}",c,m) for name,(n,b,c,m) in (("wave8",start),("probe",end))))
    print("signed",start[0],end[0],end[-1]/start[-1],sum(bool(z[-1]) for z in summary),flush=True)


def run_ledger(bank, run, source, a19):
    from a20_forecast_probe import held
    anchors = {(int(r["box"]),int(r["piece"]),r["path"]):int(r["retained"])
               for r in records(run/"parents.tsv") if r["wave"]=="probe" and r["method"]=="all"}
    ledger_probe(bank,run,source,held(a19),anchors)


if __name__=="__main__":
    import argparse
    from pathlib import Path
    from a20_forecast import Bank, A19, ARCHIVES
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("out",type=Path)
    p.add_argument("--data",type=Path,default=ARCHIVES)
    p.add_argument("--proof",type=Path)
    args = p.parse_args()
    run_ledger(Bank(args.data),args.out,args.proof or args.out.parent/"proof",args.data/A19)
