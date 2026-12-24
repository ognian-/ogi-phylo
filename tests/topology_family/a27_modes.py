"""Fresh wave 19 dormant-row forecast and scheduling trial at the d10 cap of 628."""
from argparse import ArgumentParser
from hashlib import sha256
from pathlib import Path
from time import process_time_ns
from a19_repack import check,records,table
from a25_lift import Ledger
from a25_modes_base import BASE,writer
from a25_modes_prices import groups,Model,audit
from a26_lift import MENU,history,validate
from a26_modes import PRICE,better,encode
from a27_modes_base import ADDRESS,current
from a27_cover import ARMS,LIMIT,Market,evaluate

DETAIL = ("rank arm step local bought dormant extra strict improved pivots positive imported witness")
FORECAST = ("rank step candidates predictor ids arrivals best top1 top8 regret")
FILES = ("protocol.txt","cohort.tsv","base.tsv","history.tsv","menu.tsv","discovery.tsv")
SOURCES = ("a27_modes_base","a27_lift","a27_cover","a27_modes","a26_lift","a26_cover",
           "a26_modes_dormant","a26_modes","a25_lift","a25_modes_prices")


def seal(run):
    items = [run/v for v in FILES]+[Path(__file__).with_name(k+".py") for k in SOURCES]
    return "".join(f"{sha256(p.read_bytes()).hexdigest()}  {p.name}\n" for p in items)


class Trial:
    def __init__(self,run,fit):
        self.fit = fit
        self.closed = set()
        self.events = writer(run/"trajectory.tsv",DETAIL)
        self.predict = writer(run/"forecast.tsv",FORECAST)
        path = run/"prices.tsv"
        if fit:
            self.out = writer(path,PRICE)
            self.cost = writer(run/"times.tsv","rank arm step plan_ns price_ns")
        else:
            self.source = records(path,PRICE.split())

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

    def execute(self,n,s,r,menu,cuts):
        local = [j for j,t in enumerate(menu) if int(t["donor"])==0]
        check(local==list(range(len(local))),"local menu mismatch")
        arms = (*ARMS,"local-all","union") if n in s.primary and local else ("union",)
        x = Market(s.b,cuts[:len(local)])
        model = Model(s,cuts) if self.fit else None
        for arm in arms:
            pool = arm in ("local-all","union")
            if self.fit:
                lp = model.warm.model
                check(lp.h.clearSolver()==lp.ok,"basis reset")
            live = [x.signed(r["witness"])]
            bought = ()
            for t in range(1,(2 if arm=="append" else 1)*LIMIT+1):
                start = process_time_ns()
                if pool:
                    buy = tuple(range(len(cuts))) if arm=="union" else tuple(local)
                    dormant,pred = [],{}
                else:
                    buy,dormant,pred,_ = x.choose(live,bought,arm)
                    if not buy:
                        check(max(live[-1])<=0,"missing purchase")
                        break
                extra = len((set(buy)-set(bought)) & set(dormant))
                after = process_time_ns()
                post,strict,paid = self.solve(n,s,arm,t,buy,cuts,model)
                if self.fit:
                    self.cost.writerow((n,arm,t,after-start,process_time_ns()-after))
                weak = post["witness"]!="-"
                improved = int(better(s,post,r["witness"]))
                self.events.writerow((n,arm,t,len(local),len(buy),len(dormant),extra,int(strict),
                                      improved,post["pivots"],len(paid),len(set(paid)-set(local)),int(weak)))
                if strict or not weak or pool:
                    break
                current = x.signed(post["witness"])
                if arm=="append" and dormant:
                    for name,ids,*result in evaluate(current,dormant,pred):
                        self.predict.writerow((n,t,len(dormant),name,encode(ids),*result))
                bought = buy
                live.append(current)


def run_trial(run,data,s,fit):
    check((run/"seal.sha256").read_text()==seal(run),"broken pre-price seal")
    menus = groups(run/"menu.tsv",MENU)
    prices = records(run/"base.tsv",BASE.split())
    study = Trial(run,fit)
    ancestry = {int(r["rank"]):int(r["box"]) for r in records(history(data)/"base.tsv",BASE.split())}
    for n in s.targets:
        r = next(prices)
        check(list(r.values())[:5]==list(map(str,s.setup(n))),"wrong source")
        if s.audit(r) or r["witness"]=="-":
            continue
        menu = menus.pop(n,[])
        if not menu:
            continue
        check(all(int(t["donor"])==0 or ancestry[int(t["donor"])]!=s.k[0] for t in menu),"ancestry leak")
        cuts = validate(n,Ledger(s,r),menu)
        study.execute(n,s,r,menu,cuts)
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
