"""Charge T27 policies on immutable, separately checked quote and probe ledgers."""
from a15_founder import check
from t25_tariff import bill
from t26_audit import COST
from t26_report import point
from t27_search import CHECKPOINTS

BASE=("native","shortcut","retry")
ARMS={
    "stay":(),
    "four":("four",),
    "five":("four","five"),
    "variable":("four","variable"),
    "full":("four","full"),
    "retry":("four","retry"),
    "five-retry":("four","five","retry"),
    "variable-retry":("four","variable","retry"),
    "direct-five":("five",),
    "direct-variable":("variable",),
    "direct-full":("full",),
}


def install(before,offer):
    row={**before,**offer}
    for k in COST:
        row[k]=int(before[k])+int(offer.get(k,0))
    check(bill(row)[2]-bill(before)[2]==offer["chart"]+offer["quotes"],"unbilled quote")
    return row


def paths(main,probes,offers):
    result={arm:[x["row"]for x in chain]for arm,chain in main.items()}
    start=result["shortcut"]
    check(probes[0]==start[-1],"wrong stop")
    result["retry"]=start+probes[1:]
    for h in CHECKPOINTS:
        i=min(h,len(probes)-1)
        prefix=start+probes[1:i+1]
        for m,steps in ARMS.items():
            current=prefix[:]
            for action in steps:
                old=current[-1]
                if action=="retry":
                    # No previous grant changed the left menu. The remaining
                    # draws are the same, but their failed quotes stay paid.
                    amount=int(old["quotes"])-int(probes[i]["quotes"])
                    for job in probes[i+1:]:
                        check(amount>=0 and int(job["quotes"])==int(probes[i]["quotes"]),
                              "probe cost changed")
                        current.append({**job,"quotes":amount+int(job["quotes"])})
                    break
                rec=install(old,offers[h][action])
                current.append(rec)
                if action=="full" or int(rec["price"])<int(old["price"]):
                    break
                check(rec["key"]==old["key"] and int(rec["count"])==int(old["count"]),
                      "unsuccessful action changed chart")
            result[f"r{h}-{m}"]=current
    for m,chain in result.items():
        for row in chain:
            row["tick"]=point(row)
        for a,b in zip(chain,chain[1:]):
            check(all(int(a[k])<=int(b[k])for k in COST) and int(a["price"])>=int(b["price"])
                  and (int(a["price"])>int(b["price"]) or int(b["count"])>=int(a["count"])),
                  "nonmonotone path "+m)
    return result
