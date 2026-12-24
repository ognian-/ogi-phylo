"""One additional tight family. Every surviving option must pay the site minimum."""
from a27_lift_trigger import Trigger,POINT
from a27_lift_follow import join,endpoint
from a19_repack import records,check,crosses
from a19_repack_rows import terms,parse_terms
from a20_separate import UNIT
from fractions import Fraction
from a19_repack import table
from a19_repack_rows import CAP
from a20_separate import verify_primal
from a25_modes_base import writer
from a25_modes_prices import Model,audit
from a26_lift_reserve import BRANCH,RESULT
from a26_modes import encode
from a27_modes_base import ADDRESS
from a27_lift_reprice import Prior
from a27_lift_reserve import attempt
from a27_lift_trigger import CUT,OUTCOME,PRICE,offer


class Union(Trigger):
    def residual(self,point):
        groups = {}
        for j,g in self.a.groups.items():
            body,rhs = self.a.event(j)
            if sum(point.get(i,0)*v for i,v in body)==rhs:
                groups.setdefault(tuple(o for o in g if not o&self.c.drop),j)
        return groups

    def option_lower(self,i,hub,need):
        terms = []
        for o in self.a.groups[hub]:
            alt = frozenset(self.a.decode(o))
            if alt&self.c.ban or any(crosses(u,v) for u in alt for v in need|self.fixed):
                continue
            terms.append(self.lower(i,(need|alt)-self.fixed))
        return min(terms) if terms else 254

    def conditional(self,i,hub,ids):
        clades = self.forced(ids)
        if hub not in ids:
            return self.lower(i,clades)
        return self.option_lower(i,hub,clades)

    def candidates(self,s,point):
        groups = self.residual(point)
        forced,chosen = join(s,groups)
        reasons = self.recipes(point)
        need = frozenset(reasons)
        first = frozenset(self.a.decode(chosen))-self.fixed
        eligible = [i for i in point if self.lower(i,first)>point[i]]
        print('eligible',eligible,flush=True)
        for g,hub in groups.items():
            if any(not (o&~forced) for o in g):
                continue
            for i in eligible:
                if self.option_lower(i,hub,need)<=point[i]:
                    continue
                subset = need
                for m in sorted(reasons,key=lambda x:(-len(reasons[x]),x)):
                    if self.option_lower(i,hub,subset-{m})>point[i]:
                        subset -= {m}
                ids = tuple(sorted({hub}.union(*(reasons[m] for m in subset))))
                check(self.conditional(i,hub,ids)>point[i],"lost disjunction")
                yield i,hub,ids


def follow(run,s,fit):
    prior = Prior(run)
    n = 264
    s.setup(n)
    t = Union(s)
    active = [s.cuts[j] for j in sorted(s.active)]
    def io(name,fields):
        path = run/(name+".tsv")
        return writer(path,fields) if fit else records(path,fields.split())
    proposals = io("union-cuts",CUT+" hub")
    pooled = io("union-prices",PRICE)
    branches = io("union-branches",BRANCH)
    points = io("union-points",POINT)
    events,results,closed = [],[],[]
    bank = {(tuple(parse_terms(r["body"]).items()),int(r["rhs"])):None for r in
            records(run/"trigger-cuts.tsv",CUT.split()) if int(r["rank"])==n}
    first = next(r for r in records(run/"trigger-points.tsv",POINT.split())
                 if int(r["rank"])==n and int(r["wave"])==2)
    for wave in range(1,5):
        if fit:
            text = first["vector"] if wave==1 else terms({i:v*UNIT for i,v in capture.items()})
            points.writerow((n,wave,text))
        else:
            row = next(points)
            check((int(row["rank"]),int(row["wave"]))==(n,wave),"foreign union point")
            text = row["vector"]
        point = verify_primal(s.b,s.c,text,active+list(bank))
        check(all(v%UNIT==0 for v in point.values()),"fractional union witness")
        x = {i:v//UNIT for i,v in point.items()}
        if wave==1:
            check(text==first["vector"],"wrong second-wave source")
        else:
            endpoint(run/"union-branches.tsv",s,n,f"union-{wave-1}",x)
        new = 0
        if wave>1:
            common = offer(t,x)
            cases = [(i,None,ids) for i,ids,rhs,p in common.values()]
        else:
            cases = []
        if not any(t.lower(i,t.forced(ids))>x.get(i,0) for i,_,ids in cases):
            cases = list(t.candidates(s,x))
        for i,hub,ids in cases:
            for perm in dict.fromkeys((ids,ids[::-1])):
                q,level,prices = t.lift(i,perm,hub)
                if q in bank:
                    continue
                tag = (n,wave,i,encode(perm),level,encode(prices),terms(dict(q[0])),q[1],
                       hub if hub is not None else "-")
                if fit:
                    proposals.writerow(tag)
                else:
                    check(list(next(proposals).values())==list(map(str,tag)),"incorrect union cut")
                bank[q] = tag
                new += 1
        if not new:
            print(n,wave,"no new union trigger",flush=True)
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
            check(list(post.values())[:3]==list(map(str,head)),"wrong pooled union cut")
        strict = direct = audit(s,cuts,ids,post)[0]
        gap = CAP-Fraction(int(post["numerator"]),int(post["denominator"]))
        print(n,wave,"menu",len(cuts),"left",float(gap),flush=True)
        nodes,pivots = 0,int(post["pivots"])
        if not strict:
            capture = {}
            r = attempt(n,gap,s,f"union-{wave}",cuts,1023,branches,fit,prior,capture)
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
        if nodes==1023:
            break
        if fit:
            check(capture,"missing continuation point")
    if not fit:
        check(all(next(seq,None) is None for seq in (proposals,pooled,branches,points)),"unmatched union")
    table(run/"d10-modes-follow-union.tsv",OUTCOME,events)
    table(run/"union-results.tsv",RESULT,results)
    table(run/"union-excluded.tsv",ADDRESS,sorted(closed))
