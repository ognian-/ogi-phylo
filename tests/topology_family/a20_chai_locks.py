"""Extract marginal site prices forced by paired tight supports on the wave-eight cover."""
from argparse import ArgumentParser
from collections import Counter
from pathlib import Path
from a19_chai import check, read, table
from a19_chai_audit import compatible,decode
from a20_chai import COLD,observe
from a20_chai_audit import project


def run(data,out):
    _,cols,_,_ = observe(data/COLD/"public/cold/d10/solution/witness.pb")
    pattern, owner = {},{}
    for i,c in enumerate(cols,1):
        if sum(v>1 for v in Counter(c).values())>=2:
            p = tuple(sorted(sum(1<<j for j,x in enumerate(c) if x==v) for v in set(c)))
            owner[i] = pattern.setdefault(p,i)
    check(len(pattern)==180 and len(owner)==199, "d10 pattern mapping")
    domains = read(out/"mapped.tsv")
    address = read(out/"address.tsv")
    options = {s:project(cols,[s])[1] for s in pattern.values()}
    locks = []
    for folder in sorted(out.glob("w[0-9]*")):
        if not folder.is_dir():
            continue
        i = int(folder.name[1:])-1
        row = domains[i]
        req,ban = map(decode,(row["required"],row["forbidden"]))
        k = address[i]
        seen = {}
        for r in read(folder/"pivot-scan.tsv"):
            check(int(r["contradiction"])==0 and r["lower"]==r["upper"], "unexpected new contradiction")
            site = int(r["site"])
            if site not in owner:
                continue
            s = owner[site]
            extra = int(r["upper"])-int(r["single"])
            if s in seen:
                check(extra==seen[s],"conflicting site lock")
                continue
            seen[s]=extra
            perfect = any(v<=req for v in options[s])
            paid = all(v&ban or not compatible(v,req) for v in options[s])
            check(not (perfect and extra) and (not paid or extra>0), "impossible locked price")
            locks.append((k["box"],k["piece"],k["path"],site,s,extra,int(paid),int(perfect),
                          folder.name,r["trial"],r["donor"],r["receiver"]))
    table(out/"chai-wave-prices.tsv","box piece path site owner excess paid perfect domain trial donor receiver",locks)
    print(Counter((a[5],a[6],a[7]) for a in locks))
    print("New lower",Counter(a[4] for a in locks if a[5]>a[6]))
    print("New perfect",Counter(a[4] for a in locks if not a[5] and not a[7]))


if __name__=="__main__":
    cli=ArgumentParser(description=__doc__)
    cli.add_argument("data",type=Path)
    cli.add_argument("out",type=Path)
    args=cli.parse_args()
    run(args.data,args.out)
