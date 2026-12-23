"""One-index audit of the full archival price and derivation chain. No solver."""
from argparse import ArgumentParser
from pathlib import Path
from a19_repack import check,records,table
from a21_forecast_oracle import encode
from a25_lift_ablate import controls
from a25_lift_chain import chained
from a25_lift_check import main as small
from a25_modes import locks
from a25_modes_base import BASE,POPULATION,Signed
from a25_modes_prices import acquire
from a25_modes_report import report


def replay(run,data):
    small()
    s = Signed(data)
    table(run/"history.tsv","id clause",((j,encode([q])) for j,q in enumerate(s.bank)))
    check((run/"seal.sha256").read_text()==locks(run),"wrong frozen inputs")
    closed = []
    source = records(run/"base.tsv",BASE.split())
    for n in range(1,POPULATION+1):
        r = next(source)
        addr = s.setup(n)
        check(list(r.values())[:5]==list(map(str,addr)),"wrong signed destination")
        if s.audit(r):
            closed.append(s.k)
        if n%100==0 or n==POPULATION:
            print("verified transfer",n,len(closed),flush=True)
    check(next(source,None) is None,"unused baseline")
    table(run/"base-excluded.tsv","box piece path",sorted(closed))
    acquire(run,data,False,s)
    chained(run,data,False,s)
    controls(run,data,False,s)
    report(run,data,s.b)


if __name__=="__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("run",type=Path)
    p.add_argument("data",type=Path)
    args = p.parse_args()
    replay(args.run,args.data)
