"""Separate exact, unpriced joint reachability from best-tree co-use.

A derivation gets two bits indicating use of any right from each packet
that is still absent in the active menu. Bits combine by union. Reachable
masks at the root also price the structural control 'can either packet
alone ever express a tree requiring one of its rights?'.
"""
from argparse import ArgumentParser
from collections import Counter, defaultdict
from pathlib import Path

from a15_founder import check,table
from a15_founder_native import read
from t20_menu import Alignment, PREVIOUS, SETS, decode, merged, records

def supports(e,base,a,b):
    a,b=a-base,b-base
    rows={m:{0} for m in e.tips}
    for r in sorted(base|a|b):
        m,(x,y)=r
        tag=1 if r in a else 2 if r in b else 0
        acc=rows.setdefault(m,set())
        for i in rows.get(x,()):
            for j in rows.get(y,()):
                acc.add(i|j|tag)
    active=rows[e.full]
    check(0 in active, "full base missing")
    return sum(1<<i for i in active)


def audit(root,out,publish):
    examples=[]
    stats=defaultdict(Counter)
    for cohort in ("train","held"):
        where=out/cohort
        base=out if cohort=="held" else root/PREVIOUS
        truth={(r["case"],r["a"],r["b"]):r for r in read(where/"labels.tsv")}
        pairs=defaultdict(list)
        for r in read(where/"pairs.tsv"):
            pairs[r["case"]].append(r)
        items={(r["case"],r["id"]):decode(r["rules"])for r in read(where/"nodes.tsv")}
        for panel in SETS:
            e=Alignment(root,panel)
            source=records(e,base,panel,cohort=="held")
            for g in range(4 if cohort=="held" else 6):
                case=f"{panel}-{g}"
                active=merged(source(g,0)[:3])
                next_set=merged(source(g,4))
                for r in pairs[case]:
                    i,j=r["a"],r["b"]
                    z=truth[case,i,j]
                    a,b=items[case,i],items[case,j]
                    p,q=map(int,(r["shared"],z["shared"]))
                    m0=supports(e,active,a,b)
                    m4=supports(e,next_set,a,b)
                    check((not p or m0&8) and (not q or m4&8),"infeasible co-use")
                    required=int(z["price"])<min(int(z["left"]),int(z["right"]))
                    if not m0&8:
                        kind="impossible"
                    elif m0!=15:
                        kind="dependent"
                    elif not p:
                        kind="nonminimum"
                    else:
                        kind="present"
                    if required or (not p and q):
                        examples.append([cohort,case,i,j,kind,m0,m4,
                                         int(required),int(p>0),int(q>0)])
                    for scope in ("all",panel):
                        stats[cohort,scope,kind].update(pairs=1,used=int(p>0),available=int(bool(m4&8)),
                            revival=int(not p and q>0),strict=int(int(z["price"])<int(z["base"])),
                            required=int(required),new=int(required and not p),
                            independent=int(required and m4==15))
    table(publish/"t20-reach.tsv","cohort panel kind pairs used available revival strict required new independent",
          [[*k,*(r[x]for x in ("pairs","used","available","revival","strict","required","new","independent"))]
           for k,r in sorted(stats.items())])
    table(publish/"t20-links.tsv","cohort case a b kind mask0 mask4 required now future",examples)


if __name__=="__main__":
    cli=ArgumentParser(description=__doc__)
    for x in ("root","out","publish"):
        cli.add_argument(x,type=Path)
    a=cli.parse_args()
    audit(a.root,a.out,a.publish)
