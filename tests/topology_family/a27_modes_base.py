"""Wave-19 signed d10 acquisitions and physically fresh decision panel."""
from argparse import ArgumentParser
from collections import Counter
from pathlib import Path
from a19_repack import check,pin,records,table
from a19_repack_branch import ledger
from a20_separate import primal
from a21_forecast_oracle import encode
from a23_priority import load
from a24_search import rank
from a24_forecast_bank import Warm
from a25_modes_base import BASE,Signed,clamp,writer
from a26_modes_base import A25,ADDRESS

A26 = "larch3-A26-B26.aSa3Lwr5"
COHORT = "rank box piece path fresh primary small"


def population(data):
    src = data/A26/"proof"/"refresh"
    pin(src/"leaves-19.tsv","2f4738b1686a1079c0ce30cb2620e0453003c78abdb232e2b15e9f8ba92e1bc5")
    pin(src/"origins-19.tsv","316927035dac848d5b0ad3e371975e26803e80d5f983baa795f0ca5dd00ea565")
    pin(src/"filters.tsv","f1296c8940c0dc86de26b9fd7cab89874d5eb29f279e2f4be80587f328aa8dab")
    return load(src,19)


def current(run,data):
    s = Signed(data)
    s.panel = population(data)
    s.keys = rank(s.panel)
    table(run/"history.tsv","id clause",((j,encode([q])) for j,q in enumerate(s.bank)))
    pin(run/"history.tsv","6fc688a29286c176047aeda339f04b1432a212e8eb4813ff7b19e1e4f3666db0")
    src = data/A25/"proof"
    pin(src/"leaves-17.tsv","7cfe643238cd500ee5da8eeebca0061d246b98e1cdccf12d961c77827b00ba21")
    known = ledger(src,17)
    path = data/A26/"modes"/"base.tsv"
    pin(path,"5c8b3728537f672eda32264e4bfc38ee316f1f2b76cbf3a9632141549003aad1")
    previous = {known[int(t["box"]),int(t["piece"]),t["path"]][:2] for t in records(path,BASE.split())}
    counts = Counter(k[0] for k in s.keys)
    s.targets,s.small,s.primary = [],set(),set()
    cohort = []
    for n,k in enumerate(s.keys,1):
        fresh = s.panel[k][0][:2] not in previous
        if n>97 and counts[k[0]]>9:
            continue
        if n<=97 and fresh:
            s.primary.add(n)
        if counts[k[0]]<=9:
            s.small.add(n)
        s.targets.append(n)
        cohort.append((n,*k,int(fresh),int(n in s.primary),int(n in s.small)))
    check(len(s.primary)==96 and len(s.small)==32,"population changed")
    table(run/"cohort.tsv",COHORT,cohort)
    return s


def acquire(run,s,fit):
    if fit:
        model = Warm(s.b,s.cuts)
        out = writer(run/"base.tsv",BASE)
    else:
        source = records(run/"base.tsv",BASE.split())
    closed = []
    for i,n in enumerate(s.targets,1):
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
        if i%16==0 or i==len(s.targets):
            print("base",i,n,"strict",len(closed),flush=True)
    if not fit:
        check(next(source,None) is None,"unused base price")
    table(run/"base-excluded.tsv",ADDRESS,sorted(closed))


if __name__=="__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("run",type=Path)
    p.add_argument("data",type=Path)
    p.add_argument("--fit",action="store_true")
    a = p.parse_args()
    acquire(a.run,current(a.run,a.data),a.fit)
