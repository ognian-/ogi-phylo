"""Recreate sealed rankings first. Only the optional acquisition path uses SciPy."""
import argparse
from shutil import copyfile
from hashlib import sha256
from pathlib import Path
from a19_repack import check, parse, records
from a19_repack_rows import Bank, Conditions, parse_terms
from a20_forecast import A19, forecast, ranks
from a20_forecast_ledger import run_ledger
from a20_forecast_online import matched
from a20_forecast_panels import panels
from a20_forecast_probe import acquire, held, plan
from a20_forecast_score import run_all
from a20_forecast_verify import feasible


def negative(bank,run,a19):
    def reject(f):
        try:
            f()
        except AssertionError:
            return
        raise AssertionError("altered forecast receipt accepted")

    # An earlier outcome from the test box must be invisible even through
    # the diffusion arm. Use another parent to give the kernel a peer.
    a,b = list(held(a19))[:2]
    check(a[0]!=b[0],"mutation fixture")
    v = list(bank.pair_id.values())[:6]
    data = {a:[(j,500,700000) for j in v], b:[(j,i+1,400000) for i,j in enumerate(v)]}
    initial = dict(ranks(bank,[],data))
    other = dict(ranks(bank,[(a[0],v[-1],10000)],data))
    check(initial[a]==other[a] and initial[b]!=other[b],"leaked own-box label")
    t = next(r for r in records(run/"ablate-probe.tsv") if r["kind"]=="primal" and r["retained"]=="-")
    row = list(records(run/"trials-probe.tsv"))[int(t["trial"])-1]
    key = int(row["box"]),int(row["piece"]),row["path"]
    need,ban = held(a19)[key][:2]
    cond = Conditions(bank,need|parse(row["additions"]),ban|parse(row["absent"]))
    cond.strengthen()
    den = int(t["denominator"])
    x = parse_terms(t["packing"])
    # The successful full LP has no feasible point in the cap. A primal
    # certificate for the relaxed menu cannot simply be reassigned to it.
    reject(lambda: feasible(bank,cond,x,den))
    cond.raised.difference_update(bank.pair_id.values())
    check(feasible(bank,cond,x,den)==int(t["numerator"]),"primal fixture")
    reject(lambda: feasible(bank,cond,{},den))
    reject(lambda: feasible(bank,cond,x,0))
    reject(lambda: feasible(bank,cond,dict(x,**{"foreign":1}),den))
    print("verified leave-box-out invariance and rejected four invalid points",flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("out",type=Path)
    parser.add_argument("data",type=Path)
    parser.add_argument("proof",type=Path)
    parser.add_argument("locks",type=Path)
    parser.add_argument("stage",choices=("lock","finish","both"))
    parser.add_argument("--refit",action="store_true")
    args = parser.parse_args()
    run,a19 = args.out,args.data/A19
    bank = Bank(args.data)
    if args.stage!="finish":
        for k,label,_,limit,panel in panels(bank,run,a19):
            forecast(bank,run,a19,label,panel,limit,args.refit)
            print("locked",label,flush=True)
        plan(bank,run,a19,args.refit)
    for line in args.locks.read_text().splitlines():
        digest,name = line.split()
        check(sha256((run/name).read_bytes()).hexdigest()==digest,"changed sealed forecast")
    if args.stage=="lock":
        return
    if args.refit:
        acquire(bank,run,a19)
    else:
        source = args.data / "larch3-A20-B20.Y4qyDlQF" / "forecast"
        for path in [*source.glob("ablate-*.tsv"),source/"matched.tsv",source/"trials-probe.tsv"]:
            copyfile(path,run/path.name)
    if not args.refit:
        negative(bank,run,a19)
    run_all(bank,run,a19,args.proof,args.refit)
    if args.refit:
        negative(bank,run,a19)
    run_ledger(bank,run,args.proof,a19)
    matched(bank,run,a19,args.refit)


if __name__=="__main__":
    main()
