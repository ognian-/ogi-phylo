"""Decode the ownership ledger separately from the live implementation."""
from dataclasses import dataclass
from a15_founder import check
from a15_founder_native import read
from t21_menu import uncode
from t22_audit import physical
from t23_live import SEATS
from t25_live import ARMS,frames


@dataclass(frozen=True)
class Frame:
    row:dict
    event:dict
    free:frozenset       # after incoming donor
    held:frozenset       # before purchases at this wave
    bought:frozenset
    menu:frozenset       # complete post-purchase chart

    @property
    def before(self):
        return self.free|self.held


def paths(e,folder,g):
    """Return mode-indexed prefix views and method-indexed Frame sequences."""
    views=frames(e,folder,g)
    base=folder/f"live-{g}"
    witnesses={r["key"]:physical(e,r)for r in read(base/"witnesses.tsv")}
    runs=read(base/"runs.tsv")
    events=read(base/"events.tsv")
    results={m:[]for m in ARMS}
    for r,ev in zip(runs,events,strict=True):
        m=r["method"]
        i=int(r["wave"])
        path=results[m]
        check(all(r[k]==ev[k]for k in ("group","method","wave")) and int(r["group"])==g and
              i==len(path),"wave mismatch")
        start,bank,*_=views[ARMS[m].mode]
        if i:
            prev=path[-1]
            free=prev.free|witnesses[r["donor"]]
            old=prev.held|prev.bought
            released=old&free
            held=old-released
            check(len(free-prev.free)==int(r["fresh"]),"grant mismatch")
        else:
            free=start
            held=released=frozenset()
        bought=uncode(ev["bought"])
        menu=free|held|bought
        check(released==uncode(ev["released"]) and len(released)==int(r["release"])
              and int(r["slots"])==SEATS-len(held) and len(held|bought)==int(r["pending"])<=SEATS
              and bought<=bank-(free|held) and len(menu)==int(r["rules"]) and
              witnesses[r["key"]]<=menu,"inconsistent menu")
        path.append(Frame(r,ev,free,held,bought,menu))
    return views,results
