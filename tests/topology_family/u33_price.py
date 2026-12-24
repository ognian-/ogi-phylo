"""Audit U33 paid neighbors by re-grafting them onto the source trees."""
from argparse import ArgumentParser
from collections import defaultdict
from pathlib import Path

from campaign import table
from optimal import check
from u30_oracle import decode
from u30_run import rows
from u33_check import graft
from u33_inputs import donors, windows


def audit(data,run,out):
    tests = []
    paid = defaultdict(dict)
    for z in rows(run/"u33-prices.tsv"):
        if z["group"] not in ("real","donor"):
            continue
        p = paid[z["region"]]
        t,c = z["topology"],int(z["price"])
        check(p.setdefault(t,c)==c,"inconsistent price")
    for group,generator in (("real",windows(data)),("donor",donors(data,[]))):
        for w in generator:
            prices = paid.pop(w.name)
            full = graft(w)
            for t,value in prices.items():
                tree = decode(t,w.all)
                check(full(tree)==value==w.price(tree),"unwitnessed move price")
            tests.append((group,w.name,len(prices),min(prices.values(),default="-")))
            print(*tests[-1],flush=True)
    check(not paid and len(tests)==48,"missing physical input")
    table(out/"u33-grafts.tsv","group region names lowest",tests)


if __name__=="__main__":
    p = ArgumentParser(description=__doc__)
    for v in ("data","run","out"):
        p.add_argument(v,type=Path)
    a = p.parse_args()
    audit(a.data,a.run,a.out)
