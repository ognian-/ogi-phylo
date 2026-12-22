"""What can another menu recover from a fixed A22 price on the same signs?

Only replayed strict prices are donors. Deleting a triple debit returns
its event floors to the packing at the identical site loads. A recipient
can keep any of its legal triple debits. At fixed cardinality, the
largest purchased multipliers maximize the retained integer margin.
"""
from collections import defaultdict
from a19_repack import check, records, table
from a21_forecast import LOCK_FIELDS
from a21_forecast_oracle import FIELDS, encode
from a22_forecast_grade import ARMS, offers
from a22_forecast_reuse import dual_support, margin


def price_subset(allowed, charge, initial):
    # The margin after deleting all debits cannot be positive on these
    # pair-feasible children. Restoring the most valuable rows first
    # gives a smallest support for this donor under floor replacement.
    running = initial-sum(charge.values())
    check(running<=0,"inconsistent binary control")
    keep = []
    for q in sorted(charge.keys() & allowed,key=lambda t:(-charge[t],t)):
        keep.append(q)
        running += charge[q]
        if running>0:
            return tuple(sorted(keep)),running
    return None


def read(path):
    menus = defaultdict(list)
    for r in records(path,LOCK_FIELDS.split()):
        seq = menus[int(r["parent"]),r["method"]]
        if r["rank"]!="0":
            seq.append(tuple(int(r[f"event{i}"]) for i in range(1,4)))
    return {k:tuple(v) for k,v in menus.items()}


def sparsify(run,active,won):
    q = (1,2,3)
    p = (1,2,4)
    check(price_subset({p,q},{p:2,q:5},5)==((q,),3) and
          price_subset({p},{p:2,q:5},5) is None,"floor replacement failed")
    charge = defaultdict(dict)
    for r in records(run/"menu-prices.tsv",FIELDS.split()):
        if r["strict"]=="1":
            charge[int(r["parent"])][r["stage"]] = (
                dual_support(6007,r),margin(r),int(r["denominator"]))
    before,after = (read(run.parent/"modes"/p) for p in ("lock.tsv","after.tsv"))
    legal = defaultdict(set)
    for r in records(run/"candidates.tsv"):
        if r["status"]=="shared":
            legal[int(r["parent"])].add(tuple(int(r[f]) for f in ("i","j","k")))
    rows = []
    for n in sorted(active):
        menus = offers(n,before,after)
        for arm in (*ARMS,"union"):
            available = legal[n] & set(menus[arm])
            valid = []
            for name,(debit,initial,scale) in charge[n].items():
                result = price_subset(available,debit,initial)
                if result:
                    subset,value = result
                    valid.append((len(subset),name,subset,value,scale))
            check(bool(valid)==(n in won[arm]),"inconsistent exact sparse transfer")
            if not valid:
                continue
            size,source,subset,value,scale = min(valid)
            original = charge[n]["union"][0]
            direct = original.keys()<=available
            discounted = any(name=="union" for count,name,*_ in valid)
            second = any(name!=arm for count,name,*_ in valid)
            rows.append((n,arm,int(direct),int(discounted),int(second),size,source,
                         encode(subset),value,scale))
    table(run/"sparse.tsv","parent recipient union_support union_discount other_source "
          "rows donor support margin scale",rows)
    summary = []
    for m in (*ARMS,"union"):
        group = [r for r in rows if r[1]==m]
        summary.append((m,len(group),*(sum(r[i] for r in group) for i in (2,3,4)),
                        *(sum(r[5]==j for r in group) for j in (1,2,3)),
                        sum(r[5]>3 for r in group),max((r[5] for r in group),default=0)))
    table(run/"d10-forecast-sparse.tsv","recipient strict union_support union_discount "
          "other_source one two three more largest",summary)
