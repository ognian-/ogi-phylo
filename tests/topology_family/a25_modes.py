"""Lock the first effective A24 addresses, rank integer lifts before new fits."""
from argparse import ArgumentParser
from hashlib import sha256
from pathlib import Path
from random import Random
import numpy as np
from a19_repack import check, records, table
from a19_repack_rows import terms
from a20_separate import UNIT
from a25_lift import Ledger, value
from a25_modes_base import BASE, WIDTH, Signed, writer

MENU = "rank id rhs body modulus multipliers count mixed violation exchange tariff efficacy spectral random"
ORDERS = "rank budget method ids"
METHODS = ("direct","efficacy","modular","spectral","random")
BUDGETS = (1,8)


def matrix(rows,cols):
    m = np.zeros((len(rows),len(cols)))
    for t,body in enumerate(rows):
        for i,a in body:
            m[t,cols[i]] = a
    return m


def scores(ledger,cuts):
    cols = {j-ledger.offset:0 for j in ledger.faces if j>=ledger.offset}
    cols = {i:j for j,i in enumerate(cols)}
    faces = list(ledger.faces.values())
    a = matrix([f.body for f in faces],cols)
    # Near-tight normals have high stiffness. Slack reduces stiffness at
    # scale 1/16. A checked unit of dual price doubles this local penalty.
    w = np.array([(1+f.price/ledger.scale)/(1+16*f.slack/UNIT)**2 for f in faces])
    gram = a.T @ ((w/(a*a).sum(axis=1))[:,None]*a)
    d,u = np.linalg.eigh(gram)
    check(d.min()>=-1e-8,"indefinite input geometry")
    b = matrix([body for body,rhs in cuts],cols)
    modes = (b@u)/np.sqrt(d+1/64)
    deficit = np.array([-value(q,ledger.point) for q in cuts])
    def efficacy(v):
        norm = np.sqrt((v*v).sum(axis=1))
        check((norm>0).all(),"empty offer")
        return np.rint(deficit/norm).astype(np.int64)
    return deficit,efficacy(b),efficacy(modes)


def ordinal(rank,ledger):
    proposals = ledger.search(rank)
    cuts = sorted(proposals)
    if not cuts:
        return []
    d,eff,spec = scores(ledger,cuts)
    rng = Random(257001+rank)
    lines = []
    for i,cut in enumerate(cuts):
        body,rhs = cut
        proof = proposals[cut]
        p,*mult = proof
        check(ledger.prove(proof)==cut and d[i]>0,"unproved cut")
        faces = [(ledger.faces[j],t) for j,t in mult]
        residue = sum(t*f.rhs for f,t in faces)%p
        # Mean exchange is the fallback when exact substitution has no room.
        tariff = (p-residue)*sum(f.price for f,t in faces)//sum(t for f,t in faces)
        mixed = len({len(ledger.faces[j].body) for j,t in mult if j<ledger.offset})>1
        lines.append((rank,i,rhs,terms(dict(body)),p,terms(dict(mult)),len(mult),int(mixed),
                      d[i],ledger.gain(proof),tariff,eff[i],spec[i],rng.getrandbits(52)))
    return lines


def orders(rank,rows):
    if not rows:
        return
    def priority(r,method):
        if method=="modular":
            return -int(r["exchange"]),-int(r["tariff"])
        return -int(r["violation" if method=="direct" else method]),
    for method in METHODS:
        seq = sorted(rows,key=lambda r:(*priority(r,method),int(r["count"]),int(r["id"])))
        for k in BUDGETS:
            yield rank,k,method,",".join(str(r["id"]) for r in seq[:k])
    yield rank,0,"pool",",".join(str(r["id"]) for r in rows)


def locks(root):
    items = []
    for p in (root/"history.tsv",root/"base.tsv",root/"menu.tsv",root/"orders.tsv",
              *(Path(__file__).with_name(k+".py") for k in ("a25_modes_base","a25_lift","a25_modes"))):
        items.append(f"{sha256(p.read_bytes()).hexdigest()}  {p.name}\n")
    return "".join(items)


def lock(run,data):
    s = Signed(data)
    emit = writer(run/"menu.tsv",MENU)
    plan = writer(run/"orders.tsv",ORDERS)
    source = records(run/"base.tsv",BASE.split())
    total = 0
    for n in range(1,WIDTH+1):
        r = next(source)
        check(list(r.values())[:5]==list(map(str,s.setup(n))),"address mismatch")
        if s.audit(r) or r["witness"]=="-":
            continue
        menu = ordinal(n,Ledger(s,r))
        emit.writerows(menu)
        plan.writerows(orders(n,[dict(zip(MENU.split(),v,strict=True)) for v in menu]))
        total += len(menu)
        print(n,len(menu),total,flush=True)
    (run/"seal.sha256").write_text(locks(run))


if __name__=="__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("run",type=Path)
    p.add_argument("data",type=Path)
    args = p.parse_args()
    lock(args.run,args.data)
