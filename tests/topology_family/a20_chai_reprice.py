"""Prove each transferred price from the exact A19 pressure objective and wave-eight signs."""
from argparse import ArgumentParser
from collections import defaultdict
from pathlib import Path
from a19_chai import check, digest, read, table
from a19_chai_audit import decode
from a19_repack import Proof, Screen
from a20_chai import groups


def verify(data,out,leaves):
    check(digest(out/"chai-wave-prices.tsv")=="e16e52a688fc86367e89e02dd19dff662d9c9b8252bed92deab7dc7a99af981c",
          "wrong lock transfer")
    p = Proof(data.resolve())
    screen = Screen(p,47)
    supports = groups(out/"prices/pressure-families.tsv")
    check(supports == list(p.blocks),"hybrid mapping")
    transfers = defaultdict(list)
    for r in read(out/"chai-wave-prices.tsv"):
        transfers[r["domain"]].append(r)
    trace = read(out/"prices/pressure-steps.tsv")
    inputs = read(out/"mapped.tsv")
    audit = []
    for i,(r,q,t) in enumerate(zip(read(leaves),inputs,trace,strict=True),1):
        for k in ("required","forbidden","mass","max_cells"):
            check(r[k]==q[k],"changed signed premise")
        label = f"w{i}"
        need,ban = decode(q["required"]),decode(q["forbidden"])
        paid, invalid, _, _, base, more, left, active, added = screen.assess(screen.drop(need,ban))
        chosen = [] if t["forced_blocks"]=="-" else list(map(int,t["forced_blocks"].split(",")))
        check(int(q["box"]) == int(t["box"]) == i and q["piece"]==t["piece"]=="1" and
              active==set(chosen) and added<=need and left==int(t["left"])>=0 and
              (base,more)==(int(t["site_debit"]),int(t["graph_debit"])), "wrong price premise")
        locked = {s:1 for s in paid}
        for v in transfers.pop(label,[]):
            check(all(r[k]==v[k] for k in ("box","piece","path")), "wrong lock address")
            donor,receiver = [supports[chosen[int(v[k])]] for k in ("donor","receiver")]
            s,j,e = [int(v[k]) for k in ("site","owner","excess")]
            check(s in donor and s not in receiver,"invalid movement")
            rank = lambda b: len(set(p.values(sorted(b)))) if b else 1
            old = rank(donor)-rank(set(donor)-{s})
            new = rank((*receiver,s))-rank(receiver)
            check(old==new==p.floor[s]+e,"unsupported conditional price")
            pairs = set(p.values([s,j]))
            check(len(pairs)==p.floor[s]+1==p.floor[j]+1,"non-equivalent pattern")
            check(int(v["paid"])==(j in paid) and int(v["perfect"])==any(x<=need for x in p.single[j]),
                  "incorrect singleton comparison")
            check(e>=locked.get(j,0),"inconsistent transfer")
            locked[j]=e
        remaining = p.gap - sum(p.residue[s]*e for s,e in locked.items())
        for _,a,b,w,block in p.paid:
            remaining -= w*max(int(block in invalid),sum(c*locked.get(s,0) for s,c in a.items())-b)
        check(remaining<=left,"price regression")
        audit.append((label,len(active),left,remaining,int(remaining<0)))
    check(not transfers and len(audit)==1165, "incomplete lock audit")
    table(out/"chai-wave-reprice.tsv","domain forced prior_left new_left excluded",audit)
    print("Verified",len(audit),"pieces. Direct exclusions",sum(r[-1] for r in audit))


if __name__=="__main__":
    cli=ArgumentParser(description=__doc__)
    for key in ["data","out","leaves"]:
        cli.add_argument(key,type=Path)
    args=cli.parse_args()
    verify(args.data,args.out,args.leaves)
