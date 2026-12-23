"""Fresh signed prices on A25 addresses. Never infer feasibility from an ancestor."""
from pathlib import Path
from argparse import ArgumentParser

from a19_repack import check, pin, records, table
from a20_separate import primal
from a21_forecast_oracle import encode
from a23_priority import load
from a24_search import rank
from a24_forecast_bank import Warm
from a25_modes_base import BASE, Signed, clamp, writer

A25 = "larch3-A25-B25.utnRMJaI"
WIDTH = 96
ADDRESS = "box piece path"


def population(data):
    src = data/A25/"proof"
    pin(src/"leaves-17.tsv","7cfe643238cd500ee5da8eeebca0061d246b98e1cdccf12d961c77827b00ba21")
    pin(src/"origins-17.tsv","00d841f5d4428a471d0edb54f0bcdb621c6223191b3486af1b1ab3c7c04866e5")
    pin(src/"filters.tsv","72f6b7391849080a841d8903439f1c545789b0fe37cd41071cdece8fad60a8e8")
    return load(src,17)


def current(run,data):
    s = Signed(data)
    s.panel = population(data)
    s.keys = rank(s.panel)
    table(run/"history.tsv","id clause",((j,encode([q])) for j,q in enumerate(s.bank)))
    pin(run/"history.tsv","6fc688a29286c176047aeda339f04b1432a212e8eb4813ff7b19e1e4f3666db0")
    return s


def acquire(run,s,fit):
    path = run/"base.tsv"
    if fit:
        model = Warm(s.b,s.cuts)
        out = writer(path,BASE)
    else:
        source = records(path,BASE.split())
    closed = []
    for n in range(1,WIDTH+1):
        addr = s.setup(n)
        if fit:
            result = model.solve(s.c,s.active)
            w = "-" if result[3] else primal(s.b,s.c,clamp(s.c,model.model.point),model.model.rows)
            line = (*addr,*result,w)
            out.writerow(line)
            r = dict(zip(BASE.split(),line,strict=True))
        else:
            r = next(source)
            check(list(r.values())[:5]==list(map(str,addr)),"wrong address")
        if s.audit(r):
            closed.append(s.k)
        if n%8==0:
            print("base",n,"strict",len(closed),flush=True)
    if not fit:
        check(next(source,None) is None,"unused base price")
    table(run/"base-excluded.tsv",ADDRESS,sorted(closed))


if __name__=="__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("run",type=Path)
    p.add_argument("data",type=Path)
    p.add_argument("--fit",action="store_true")
    args = p.parse_args()
    acquire(args.run,current(args.run,args.data),args.fit)
