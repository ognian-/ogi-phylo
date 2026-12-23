"""Post-study diagnostic on the already locked forecasts of local-cut activations."""
from collections import Counter
import numpy as np
from a19_repack import check,table
from a19_repack_rows import parse_terms
from a20_separate import UNIT
from a25_modes_prices import groups
from a26_lift import MENU
from a26_modes import order
from a26_cover import point


def arrivals(run,bank,base,prices,details,arms):
    menu = groups(run/"menu.tsv",MENU)
    initial = {int(r["rank"]):r["witness"] for r in base}
    stats = {k:Counter() for k in arms}
    current = None
    cols = {k:i for i,k in enumerate(bank.copies)}
    for t,d in zip(prices,details,strict=True):
        arm = t["arm"]
        if arm not in arms or t["witness"]=="-":
            continue
        n = int(t["rank"])
        if n!=current:
            items = [r for r in menu[n] if r["donor"]=="0"]
            a = np.zeros((len(items),len(cols)),dtype=np.int64)
            rhs = np.zeros(len(items),dtype=np.int64)
            for i,r in enumerate(items):
                check(int(r["id"])==i,"nonlocal cut in prefix")
                for j,v in parse_terms(r["body"]).items():
                    a[i,cols[j]] = v
                rhs[i] = UNIT*int(r["rhs"])
            current = n
            previous = {}
        last = previous.get(arm,initial[n])
        previous[arm] = t["witness"]
        old = rhs>a@point(bank,last)
        new = rhs>a@point(bank,t["witness"])
        if not new.any():
            continue
        just = new&~old
        direct,forecast = order(d["current"]),order(d["forecast"])
        check(len(direct)==len(forecast)>0,"no local forecast")
        b = stats[arm]
        b["eligible"] += 1
        b["changed"] += direct[0]!=forecast[0]
        b["new"] += int(just.any())
        for name,ids in (("current",direct),("spectral",forecast)):
            b[name+"1"] += int(just[ids[0]])
            b[name+"8"] += int(any(just[j] for j in ids))
        b["wins"] += int(new[forecast[0]] and not new[direct[0]])
        b["losses"] += int(new[direct[0]] and not new[forecast[0]])
    stats["all"] = sum(stats.values(),Counter())
    fields = "eligible changed new current1 spectral1 current8 spectral8 wins losses"
    table(run/"d10-modes-arrivals.tsv","arm "+fields,
          ((name,*(vals[k] for k in fields.split())) for name,vals in stats.items()))
