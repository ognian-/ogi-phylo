"""Local and held-box templates for the new wave 19 panel."""
from argparse import ArgumentParser
from pathlib import Path
from a19_repack import check,records
from a25_lift import Ledger
from a25_modes_base import BASE,writer
from a26_lift import MENU,DISCOVERY,templates,history,line,localize
from a27_modes_base import current


def generate(run,data,s):
    catalog = templates(history(data),len(s.b.rows)+len(s.cuts))
    print("distinct templates",len(catalog),flush=True)
    out = writer(run/"menu.tsv",MENU)
    work = writer(run/"discovery.tsv",DISCOVERY)
    source = records(run/"base.tsv",BASE.split())
    for n in s.targets:
        r = next(source)
        check(list(r.values())[:5]==list(map(str,s.setup(n))),"wrong address")
        if s.audit(r) or r["witness"]=="-":
            continue
        ledger = Ledger(s,r)
        own = ledger.search(n+27000)
        foreign,bill = localize(ledger,catalog)
        offers = {q:(0,-1,p) for q,p in sorted(own.items())}
        offers.update((q,v) for q,v in sorted(foreign.items()) if q not in own)
        for i,(q,(donor,t,proof)) in enumerate(offers.items()):
            out.writerow(line(n,i,donor,t,q,proof,ledger))
        work.writerow((n,*s.k,len(own),bill["templates"],bill["eligible"],bill["rounded"],len(offers)-len(own)))
        print(n,len(own),len(offers)-len(own),flush=True)


if __name__=="__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("run",type=Path)
    p.add_argument("data",type=Path)
    a = p.parse_args()
    generate(a.run,a.data,current(a.run,a.data))
