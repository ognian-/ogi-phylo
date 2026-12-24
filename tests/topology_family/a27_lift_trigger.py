"""Checked conditional site bounds from the intersection of tight block options."""
from collections import Counter
from functools import lru_cache
from random import Random
from a19_repack import check,table,records,crosses
from a19_repack_rows import terms,parse_terms,CAP
from a20_separate import UNIT
from a27_lift_follow import soft,hierarchy,endpoint


from fractions import Fraction
from a27_lift_reserve import attempt
from a27_lift_reprice import Prior
from a25_modes_base import writer
from a25_modes_prices import Model,audit
from a26_lift_reserve import BRANCH,RESULT
from a27_modes_base import ADDRESS
from a26_modes import encode
from a20_separate import verify_primal

class Trigger:
    def __init__(self,s):
        self.b,self.c,self.a = s.b,s.c,s.atlas
        self.whole = (1<<s.b.proof.n)-1
        self.fixed = frozenset(x for x in s.c.need if x.bit_count()>1)
        self.lower = lru_cache(maxsize=16384)(self._lower)
        self.parts = lru_cache(maxsize=256)(self._parts)
        self.forced = lru_cache(maxsize=4096)(self._forced)

    def _parts(self,masks):
        return hierarchy(self.b.proof.n,sorted(self.fixed|masks|{self.whole}))

    def _lower(self,i,masks):
        p = self.b.proof
        return soft(self.parts(masks),p.cols[i-1])-p.floor[i]

    def _forced(self,ids):
        """Independent clade checks. No discovery pivot or bit masks."""
        must = self.fixed
        while True:
            result = set(must)
            for j in ids:
                choices = [frozenset(self.a.decode(mask)) for mask in self.a.groups[j]]
                ok = [g for g in choices if not g&self.c.ban and
                      not any(crosses(u,v) for u in g for v in must)]
                check(ok,"dead event")
                result.update(frozenset.intersection(*ok))
            updated = frozenset(result)
            if must==updated:
                return updated-self.fixed
            must = updated

    def recipes(self,point):
        """Keep short explanations for each necessary clade. Each explanation is a set of events."""
        rows = {}
        for j,g in self.a.groups.items():
            body,rhs = self.a.event(j)
            if sum(point.get(i,0)*v for i,v in body)==rhs:
                rows[j] = [o for o in g if not o&self.c.drop]
        reason = {}
        while True:
            added = {}
            for j,g in rows.items():
                live,why = [],{j}
                for o in g:
                    denial = [s for q,s in reason.items() if self.a.kills(q)&o]
                    if denial:
                        why.update(min(denial,key=lambda x:(len(x),tuple(sorted(x)))))
                    else:
                        live.append(o)
                check(live,"infeasible join")
                must = live[0]
                for option in live[1:]:
                    must &= option
                for m in self.a.decode(must):
                    q = self.b.bit[m]
                    if q not in reason:
                        added.setdefault(q,set()).add(frozenset(why))
            if not added:
                break
            for q,v in added.items():
                reason[q] = min(v,key=lambda x:(len(x),tuple(sorted(x))))
        return {self.a.decode(q)[0]:v for q,v in reason.items() if self.a.decode(q)[0] not in self.fixed}

    def proposals(self,point,rounds=3):
        reasons = self.recipes(point)
        forced = frozenset(reasons)
        rng = Random(271733)
        candidates = set()
        for i in self.b.copies:
            value = point.get(i,0)
            baseline = self.lower(i,frozenset())
            if baseline>self.c.paid.get(i,0):
                candidates.add((i,()))
            if self.lower(i,forced)<=value or baseline>value:
                continue
            order = sorted(reasons,key=lambda x:(-len(reasons[x]),x))
            for _ in range(rounds):
                subset = forced
                for m in order:
                    if self.lower(i,subset-{m})>value:
                        subset -= {m}
                ids = tuple(sorted(set.union(*(set(reasons[x]) for x in subset))))
                check(subset<=self.forced(ids),"lost clade in proof")
                candidates.add((i,ids))
                rng.shuffle(order)
        return sorted(candidates)


    def lift(self,i,ids,hub=None):
        """Sequentially lift the trigger prices. Check every possible tight subset."""
        base = self.lower(i,frozenset())
        def lower(keep):
            return self.lower(i,self.forced(keep)) if hub is None else self.conditional(i,hub,keep)
        full = lower(ids)
        k = min(len(ids),6)
        bound = []
        for mask in range(1<<k):
            keep = tuple(j for z,j in enumerate(ids) if not mask>>z&1)
            bound.append(lower(keep))
        price = [full-base]*len(ids)
        def charge(mask):
            return sum(p for z,p in enumerate(price) if mask>>z&1)
        for z in range(k):
            price[z] = max(0,max(full-bound[t|(1<<z)]-charge(t) for t in range(1<<z)))
        # Every event has an integral nonnegative slack. If any unlifted
        # event fails, full-base suffices. Otherwise check the exact subset.
        check(all(p>=full-base for p in price[k:]) and
              all(rhs+charge(t)>=full for t,rhs in enumerate(bound)),"invalid trigger")
        body = Counter({i:1})
        rhs = full
        for j,p in zip(ids,price,strict=True):
            if p:
                coeff,b = self.a.event(j)
                for col,v in coeff:
                    body[col] += v*p
                rhs += b*p
        return (tuple(sorted(body.items())),rhs),full,price


def offer(t,point):
    result = {}
    for i,ids in t.proposals(point):
        for order in dict.fromkeys((ids,ids[::-1])):
            q,rhs,prices = t.lift(i,order)
            result.setdefault(q,(i,order,rhs,prices))
    return result


PRICE = "rank wave count pivots numerator denominator strict packing witness"
CUT = "rank wave site events excess prices body rhs"
POINT = "rank wave vector"
OUTCOME = "rank wave offers added gap pivots pooled nodes total_pivots strict"
WAVES = 6


def execute(run,s,fit):
    prior = Prior(run)
    def io(name,fields):
        path = run/(name+".tsv")
        return writer(path,fields) if fit else records(path,fields.split())
    proposals = io("trigger-cuts",CUT)
    pooled = io("trigger-prices",PRICE)
    branches = io("trigger-branches",BRANCH)
    points = io("trigger-points",POINT)
    events,results,closed = [],[],[]
    for n in (264,1970):
        s.setup(n)
        t = Trigger(s)
        bank = {}
        active = [s.cuts[j] for j in sorted(s.active)]
        for wave in range(1,WAVES+1):
            if fit:
                if wave==1:
                    text = (run/f"point-{n}.txt").read_text().strip()
                else:
                    text = terms({i:v*UNIT for i,v in capture.items()})
                points.writerow((n,wave,text))
            else:
                row = next(points)
                check((int(row["rank"]),int(row["wave"]))==(n,wave),"foreign trigger point")
                text = row["vector"]
            point = verify_primal(s.b,s.c,text,active+list(bank))
            check(all(v%UNIT==0 for v in point.values()),"fractional integer witness")
            x = {i:v//UNIT for i,v in point.items()}
            if wave==1:
                check(text==(run/f"point-{n}.txt").read_text().strip(),"wrong first point")
            else:
                endpoint(run/"trigger-branches.tsv",s,n,f"wave-{wave-1}",x)
            rows = offer(t,x)
            new = 0
            for q,(i,ids,level,prices) in rows.items():
                if q in bank:
                    continue
                tag = (n,wave,i,encode(ids),level,encode(prices),terms(dict(q[0])),q[1])
                if fit:
                    proposals.writerow(tag)
                else:
                    check(list(next(proposals).values())==list(map(str,tag)),"incorrect trigger")
                bank[q] = tag
                new += 1
            if not new:
                print(n,wave,"no new trigger",flush=True)
                break
            cuts = list(bank)
            ids = tuple(range(len(cuts)))
            head = (n,wave,len(cuts))
            if fit:
                data = (*head,*Model(s,cuts).solve(ids))
                pooled.writerow(data)
                post = dict(zip(PRICE.split(),data,strict=True))
            else:
                post = next(pooled)
                check(list(post.values())[:3]==list(map(str,head)),"wrong pooled trigger")
            direct = audit(s,cuts,ids,post)[0]
            strict = direct
            gap = CAP-Fraction(int(post["numerator"]),int(post["denominator"]))
            print(n,wave,"menu",len(cuts),"left",float(gap),flush=True)
            nodes,pivots = 0,int(post["pivots"])
            if not strict:
                capture = {}
                r = attempt(n,gap,s,f"wave-{wave}",cuts,511,branches,fit,prior,capture)
                results.append(r)
                nodes = r[9]
                pivots += r[11]
                strict = bool(r[-1])
            events.append((n,wave,len(cuts),new,f"{float(gap):.10g}",post["pivots"],
                           int(direct),nodes,pivots,int(strict)))
            print(*events[-1],flush=True)
            if strict:
                closed.append(s.k)
                break
            if nodes==511:
                break
            if fit:
                check(capture,"missing continuation point")
    if not fit:
        check(all(next(seq,None) is None for seq in (proposals,pooled,branches,points)),"unmatched trigger")
    table(run/"d10-modes-follow-trigger.tsv",OUTCOME,events)
    table(run/"trigger-results.tsv",RESULT,results)
    table(run/"trigger-excluded.tsv",ADDRESS,sorted(closed))
