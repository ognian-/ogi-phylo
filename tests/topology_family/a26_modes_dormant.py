"""Exploratory dormant-row diagnostic on sealed A26 weak trajectories.

Reconstruct each predictor from the strict prefix of its own response
history. Fixed purchase choices are never changed and no new LP is fit.
"""
from argparse import ArgumentParser
from collections import Counter,defaultdict
from pathlib import Path
from types import SimpleNamespace
import numpy as np

from a19_repack import check,table,pin
from a19_repack_rows import Bank,parse_terms
from a20_separate import UNIT
from a25_modes_base import BASE
from a25_modes_prices import groups
from a26_cover import Historical,Market,point,top,scaled,ARMS,RIDGE,RANK
from a26_lift import MENU
from a26_modes import PRICE,DETAIL,order,seal


def motion(view,buy,v):
    u = view[list(buy)]
    return -view@(u.T@np.linalg.solve(u@u.T+RIDGE**2*np.eye(len(buy)),v[list(buy)]))


def diagnose(root,data,out):
    expected = Path(__file__).resolve().parents[2]/"publication"/"A26-B26"/"d10-modes-report.sha256"
    for line in expected.read_text().splitlines():
        code,name = line.split()
        if name in ("seal.sha256","prices.tsv","trajectory.tsv"):
            pin(root/name,code)
    check((root/"seal.sha256").read_text()==seal(root),"wrong sealed menus")
    base = groups(root/"base.tsv",BASE)
    prices = groups(root/"prices.tsv",PRICE)
    info = groups(root/"trajectory.tsv",DETAIL)
    menus = groups(root/"menu.tsv",MENU)
    b = Bank(data)
    hist = Historical(data,b)
    stats = defaultdict(Counter)
    for n in sorted(prices):
        r, = base[n]
        s = SimpleNamespace(b=b,k=(int(r["box"]),))
        cuts = [(tuple(parse_terms(t["body"]).items()),int(t["rhs"])) for t in menus[n]]
        x = Market(s,r,menus[n],cuts,hist)
        def signed(w):
            return (x.budget-x.a@point(b,w))/UNIT/x.norm
        normals = x.a/x.norm[:,None]
        donors = hist.deltas[hist.boxes!=s.k[0]]
        raw = normals@((donors-donors.mean(axis=0)).T/np.sqrt(len(donors)))
        design = np.column_stack((np.ones(len(cuts)),np.log(x.norm),x.base/UNIT/x.norm))
        for t,d in zip(prices[n],info[n],strict=True):
            bank,method = ARMS[t["arm"]]
            if method=="pool" or t["witness"]=="-":
                continue
            ids = x.banks[bank]
            if t["step"]=="1":
                history = [x.base]
                current = previous = signed(r["witness"])
                static = x.scores(history,ids)[2]
                active = list(ids)
                untruncated = raw-design@np.linalg.lstsq(design[active],raw[active],rcond=1e-10)[0]
            check(len(history)==int(t["step"]),"chronological error")
            buy = order(t["ids"])
            live = x.scores(history,ids)[2]
            step = motion(live,buy,np.maximum(0,current))
            temporal = live[:,RANK:]
            complete = np.column_stack((untruncated,temporal))
            # Match the stored top eight over all unpurchased local rows
            # before restricting to rows with zero current violation.
            original = [j for j in x.local if j not in buy]
            ordered = top(original,scaled(np.maximum(0,np.maximum(0,current)+step)),8)
            check(ordered==order(d["forecast"]),"changed historical forecast")
            candidates = [j for j in original if current[j]<=0]
            options = {"margin":current,
                       "trend":2*current-previous,
                       "site":current+motion(normals,buy,np.maximum(0,current)),
                       "donor":current+motion(static,buy,np.maximum(0,current)),
                       "temporal-only":current+motion(temporal,buy,np.maximum(0,current)),
                       "untruncated":current+motion(complete,buy,np.maximum(0,current)),
                       "dynamic":current+step,
                       "movement":step}
            # No access to the next weak point until all predictions are set.
            picks = {k:top(candidates,scaled(v),8) for k,v in options.items()}
            previous,current = current,signed(t["witness"])
            history.append(x.evaluate(t["witness"]))
            if not candidates or max(current[j] for j in candidates)<=0:
                continue
            best = max(current[j] for j in candidates)
            for name,q in picks.items():
                for group in (0,n):
                    row = stats[group,name]
                    row["events"] += 1
                    row["first"] += int(current[q[0]]>0)
                    row["eight"] += int(any(current[j]>0 for j in q))
                    row["regret"] += int(round(UNIT*(best-max(current[q[0]],0))))
    summary = []
    ranks = sorted({n for n,_ in stats if n})
    for name in sorted({m for n,m in stats}):
        record = stats[0,name]
        total = record["events"]
        cost = sum(stats[n,name]["regret"]/stats[n,name]["events"] for n in ranks)
        wins = sum(stats[n,name]["regret"]<stats[n,"margin"]["regret"] for n in ranks)
        losses = sum(stats[n,name]["regret"]>stats[n,"margin"]["regret"] for n in ranks)
        summary.append((name,total,record["first"],record["eight"],f'{record["regret"]/total/UNIT:.10g}',
                        len(ranks),f"{cost/len(ranks)/UNIT:.10g}",wins,losses))
    table(out/"d10-modes-dormant.tsv","predictor arrivals top1 top8 mean_regret addresses "
          "mean_by_address wins_vs_margin losses_vs_margin",summary)


if __name__=="__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("run",type=Path)
    p.add_argument("data",type=Path)
    p.add_argument("output",type=Path)
    a = p.parse_args()
    diagnose(a.run,a.data,a.output)
