"""Which paid triples can a verified weaker point separate from the rest?

This lightweight cross-check is run only after authenticating the primary
and exploratory price archives. It never has to solve another LP.
"""
import csv
from pathlib import Path
import sys


def rows(path):
    with path.open() as stream:
        yield from csv.DictReader(stream,delimiter="\t")


def terms(raw):
    return {} if raw=="-" else {int(i):int(x) for i,x in (t.split("=") for t in raw.split(","))}


def check(condition):
    if not condition:
        raise ValueError("foreign complement comparison")


def report(root, catalog):
    bank = {int(r["row"]):(terms(r["body"]),int(r["rhs"])) for r in rows(catalog)}
    check(len(bank)==6007)
    def gap(point,j):
        body,rhs = bank[j] if j>=0 else ({-j:1},0)
        return sum(point.get(i,0)*c for i,c in body.items())-10**9*rhs

    def key(r):
        return r["box"],r["piece"],r["path"]

    extras = {key(r) for r in rows(root/"after-excluded.tsv")}
    check(len(extras)==1)
    target = next(iter(extras))
    data = {r["stage"]:r for name in ("menu-prices.tsv","after-prices.tsv")
            for r in rows(root/name) if key(r)==target}
    strict = data["after-modes"]
    check(strict["strict"]=="1")
    offered = {tuple(int(r[f"event{i}"]) for i in range(1,4)):int(r["rank"])
               for r in rows(root.parent/"modes/after.tsv") if key(r)==target and r["method"]=="modes"}
    check(sorted(offered.values())==list(range(1,33)))
    clauses = [tuple(map(int,c.split(","))) for c in strict["clauses"].split(";")]
    paid = {clauses[j-len(bank)]:x for j,x in terms(strict["packing"]).items()
            if j>=len(bank) and len(clauses[j-len(bank)])==3}
    check(len(paid)==3 and paid.keys()<=offered.keys())
    den = int(strict["denominator"])
    margin = int(strict["numerator"])-628*den
    check(margin>0)
    out = csv.writer(sys.stdout,delimiter="\t",lineterminator="\n")
    out.writerow("parent box piece path witness missed_menu missed_paid rank i j k slack_1e9 multiplier margin denominator".split())
    for source in ("union","after-direct"):
        weak = data[source]
        check(weak["strict"]=="0" and weak["parent"]==strict["parent"])
        point = terms(weak["witness"])
        slacks = {q:sum(gap(point,i) for i in q) for q in offered}
        missing = {q for q,s in slacks.items() if s<10**9}
        subset = paid.keys() & missing
        check(len(subset)==1 and (source!="union" or len(missing)==1))
        q = next(iter(subset))
        check(offered[q]==(32 if source=="union" else 17))
        check(sum(v*(10**9-slacks[t]) for t,v in paid.items())>=10**9*margin)
        out.writerow([strict["parent"],*target,source,len(missing),len(subset),offered[q],
                      *q,slacks[q],paid[q],margin,den])


if __name__=="__main__":
    report(Path(sys.argv[1]),Path(sys.argv[2]))
