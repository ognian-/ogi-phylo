"""Chronological cover study. Full-integral replay from fresh and transferred lifts."""
from argparse import ArgumentParser
from collections import Counter
from hashlib import sha256
from pathlib import Path
from time import process_time_ns

from a19_repack import check, records, table
from a19_repack_rows import parse_terms
from a20_separate import UNIT
from a25_lift import Ledger
from a25_modes_base import BASE, writer
from a25_modes_prices import groups, Model, audit
from a26_modes_base import WIDTH, ADDRESS, current
from a26_lift import MENU, validate, history
from a26_cover import LIMIT, ARMS, Historical, Market, assess

PRICE = "rank box piece path arm step ids pivots numerator denominator strict packing witness"
DETAIL = ("rank arm step menu size signatures visits paid imported strict improved "
          "pivots positive positive_imported point free current forecast")
PREDICT = ("rank arm step positive_remaining direct1 direct8 regret1 spectral1 spectral8 regret2")
MOTION = "rank old_points axes rows direct_missing spectral_missing"
FILES = ("protocol.txt","base.tsv","history.tsv","menu.tsv","discovery.tsv")
SOURCES = ("a26_modes_base","a26_lift","a26_cover","a26_modes","a25_lift","a25_modes_prices")


def seal(run):
    items = [run/v for v in FILES]+[Path(__file__).with_name(k+".py") for k in SOURCES]
    return "".join(f"{sha256(p.read_bytes()).hexdigest()}  {p.name}\n" for p in items)


def encode(ids):
    return ",".join(map(str,ids)) or "-"


def order(source):
    return tuple(map(int,source.split(","))) if source!="-" else ()


def better(s,r,w):
    bound = s.b.base*UNIT+sum(s.b.copies[i]*x for i,x in parse_terms(w).items())
    return int(r["numerator"])*UNIT>int(r["denominator"])*bound


class Trial:
    def __init__(self,run,fit):
        self.fit = fit
        self.closed = set()
        self.rankings = writer(run/"nominations.tsv",MOTION)
        self.events = writer(run/"trajectory.tsv",DETAIL)
        self.predict = writer(run/"forecast.tsv",PREDICT)
        self.usage = writer(run/"work.tsv","rank arm step reads axes solves failures")
        path = run/"prices.tsv"
        if fit:
            self.out = writer(path,PRICE)
            self.cost = writer(run/"times.tsv","rank phase cpu_ns")
        else:
            self.source = records(path,PRICE.split())

    def timer(self,n,phase,before):
        if self.fit:
            self.cost.writerow((n,phase,process_time_ns()-before))

    def solve(self,n,s,arm,t,buy,cuts,model):
        head = (n,*s.k,arm,t,encode(buy))
        if self.fit:
            line = (*head,*model.solve(buy))
            self.out.writerow(line)
            post = dict(zip(PRICE.split(),line,strict=True))
        else:
            post = next(self.source)
            check(list(post.values())[:7]==list(map(str,head)),"wrong purchase")
        strict,paid = audit(s,cuts,buy,post)
        if strict:
            self.closed.add(s.k)
        return post,strict,paid

    def execute(self,n,s,r,market,cuts):
        a,b = market.nominations.values()
        self.rankings.writerow((n,market.support,market.axes.shape[1],len(cuts),encode(a),encode(b)))
        model = Model(s,cuts) if self.fit else None
        local = set(market.local)
        for arm,(bank,method) in ARMS.items():
            # No basis, primal or historical point is passed between arms.
            if self.fit:
                lp = model.warm.model
                check(lp.h.clearSolver()==lp.ok,"basis reset")
            live = [market.base]
            ids = market.banks[bank]
            buy = ()
            for t in range(1,LIMIT+1):
                start = process_time_ns()
                if method=="pool":
                    count,visits,buy,pred = 0,0,ids,((),())
                else:
                    buy,count,visits,axes = market.choose(method,ids,live,buy)
                    if not buy:
                        check(any(all(v[j]==0 for j in ids) for v in live),"missed cover")
                        break
                    pred = market.predict(live[-1],buy,axes)
                self.timer(n,arm+"-plan",start)
                start = process_time_ns()
                post,strict,paid = self.solve(n,s,arm,t,buy,cuts,model)
                self.timer(n,arm+"-price",start)
                weak = post["witness"]!="-"
                improved = int(better(s,post,r["witness"]))
                free = "-"
                if weak and method!="pool":
                    v,response = assess(market,post,buy,pred)
                    free = response[0]
                    self.predict.writerow((n,arm,t,*response))
                    live.append(v)
                self.events.writerow((n,arm,t,bank,len(ids),count,visits,len(buy),len(set(buy)-local),
                                      int(strict),improved,post["pivots"],len(paid),len(set(paid)-local),
                                      int(weak),free,*(encode(q) for q in pred)))
                self.usage.writerow((n,arm,t,0 if method=="pool" else len(ids)*t,
                                     0 if method=="pool" else axes.shape[1],1,int(not strict)))
                if strict or not weak or method=="pool":
                    break


def run_trial(run,data,s,fit):
    check((run/"seal.sha256").read_text()==seal(run),"broken pre-price seal")
    menus = groups(run/"menu.tsv",MENU)
    hist = Historical(data,s.b)
    prices = records(run/"base.tsv",BASE.split())
    study = Trial(run,fit)
    ancestry = {int(r["rank"]):int(r["box"]) for r in records(history(data)/"base.tsv",BASE.split())}
    for n in range(1,WIDTH+1):
        start = process_time_ns()
        r = next(prices)
        check(list(r.values())[:5]==list(map(str,s.setup(n))),"wrong source")
        if s.audit(r) or r["witness"]=="-":
            continue
        menu = menus.pop(n,[])
        if not menu:
            continue
        check(all(int(t["donor"])==0 or ancestry[int(t["donor"])]!=s.k[0] for t in menu),"ancestry leak")
        cuts = validate(n,Ledger(s,r),menu)
        market = Market(s,r,menu,cuts,hist)
        study.timer(n,"prepare",start)
        study.execute(n,s,r,market,cuts)
        print(n,len(cuts),"strict",len(study.closed),flush=True)
    check(not menus and next(prices,None) is None,"unused proposals")
    if not fit:
        check(next(study.source,None) is None,"trailing price")
    table(run/"lift-excluded.tsv",ADDRESS,sorted(study.closed))


if __name__=="__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("run",type=Path)
    p.add_argument("data",type=Path)
    p.add_argument("--fit",action="store_true")
    p.add_argument("--seal",action="store_true")
    args = p.parse_args()
    if args.seal:
        (args.run/"seal.sha256").write_text(seal(args.run))
    else:
        run_trial(args.run,args.data,current(args.run,args.data),args.fit)
