"""Simultaneous necessary clades of integer-tight events, and conditional site cuts.

A slack is identified by its immutable projection index on this signed parent.
Only the proposal uses the current point. Every retained row has a fresh proof.
"""
from collections import Counter
from functools import lru_cache

from a19_repack import check, crosses
from a19_repack_rows import terms
from a20_separate import UNIT
from a27_lift_follow import soft
from a27_soft import Layers
from independent import hierarchy

CUT = 'rank wave site events hub base full charge body rhs'


class Support:
    def __init__(self,s):
        self.b,self.c,self.a = s.b,s.c,s.atlas
        self.fixed = frozenset(x for x in self.c.need if x.bit_count()>1)
        self.sites = list(self.b.copies)
        self.model = Layers(self.b.proof.n,{i:self.b.proof.cols[i-1] for i in self.sites})
        self.index = {i:j for j,i in enumerate(self.sites)}
        self.floors = lru_cache(1024)(self._floors)
        self.options = {j:tuple(sorted(set(t for t in raw if not t&self.c.drop)))
                        for j,raw in self.a.groups.items()}
        self.base = self.floors(0)
        self.closure = lru_cache(4096)(self._closure)

    def _floors(self,mask):
        need = self.fixed | frozenset(self.a.decode(mask))
        scores = self.model.evaluate(need)
        return tuple(max(x-self.b.proof.floor[i],self.c.paid.get(i,0))
                     for i,x in zip(self.sites,scores,strict=True))

    def _closure(self,ids):
        force = 0
        while True:
            bad = self.a.kills(force)
            nxt = force
            for j in ids:
                common = None
                for o in self.options[j]:
                    if not o&bad:
                        common = o if common is None else common&o
                        if not common:
                            break
                if common is None:
                    return None
                nxt |= common
            if nxt==force:
                return force
            if self.a.kills(nxt)&nxt:
                return None
            force = nxt

    def floor(self,ids,hub):
        forced = self.closure(ids)
        if forced is None:
            return None
        if hub is None:
            return self.floors(forced)
        bad = self.a.kills(forced)
        choices = {forced|q for q in self.options[hub] if not q&bad}
        return tuple(map(min,zip(*(self.floors(c) for c in sorted(choices)),strict=True)))

    def verify(self,ids,hub,i):
        """Rebuild the propagation without bit encodings, reprice one site by Sankoff."""
        check(ids==tuple(sorted(set(ids))) and all(j in self.a.groups for j in ids),'invalid events')
        check(hub is None or hub in ids,'unknown hub')
        choices = {j:[frozenset(self.a.decode(o)) for o in self.a.groups[j]] for j in ids}
        must = self.fixed
        while True:
            new = set(must)
            for j,opts in choices.items():
                ok = [opt for opt in opts if not opt&self.c.ban and
                      not any(crosses(u,v) for u in opt for v in must)]
                if not ok:
                    check(i==0,'unnecessary site')
                    return 0,1
                choices[j] = ok
                new.update(frozenset.intersection(*ok))
            if must==new:
                break
            if any(crosses(u,v) for u in new for v in new):
                check(i==0,'crossed requirements')
                return 0,1
            must = frozenset(new)
        check(i in self.index,'no proof of contradiction')
        p = self.b.proof
        def lower(need):
            part = hierarchy(p.n,sorted(need|{(1<<p.n)-1}))
            return max(self.c.paid.get(i,0),soft(part,p.cols[i-1])-p.floor[i])
        level = lower(must) if hub is None else min(lower(must|o) for o in choices[hub])
        return lower(self.fixed),level

    def prove(self,site,ids,hub,*,audit=False):
        base,full = self.verify(ids,hub,site)
        check(full>base,'unproductive premise')
        # Lift the first four charges. The others cover the entire loss
        # on their own. Re-evaluate the exact retained subfamily in each case.
        k = min(4,len(ids)) if site else 0
        lower = []
        for mask in range(1<<k):
            keep = tuple(j for z,j in enumerate(ids) if not mask>>z&1)
            if not mask:
                lower.append(full)
                continue
            floors = self.floor(keep, hub if hub in keep else None)
            check(floors is not None, 'inconsistent subfamily')
            lower.append(floors[self.index[site]])
            if audit:
                check(self.verify(keep,hub if hub in keep else None,site)==(base,lower[-1]),
                      "wrong price on lifted subfamily")
        price = [full-base]*len(ids)
        def charge(mask):
            return sum(p for z,p in enumerate(price) if mask>>z&1)
        for z in range(k):
            price[z] = max(0,max(full-lower[m|(1<<z)]-charge(m) for m in range(1<<z)))
        check(all(payment+charge(m)>=full for m,payment in enumerate(lower))
              and all(p>=full-base for p in price[k:]), 'uncovered premise')
        body = Counter({site:1}) if site else Counter()
        rhs = full
        for j,w in zip(ids,price,strict=True):
            if w:
                row,floor = self.a.event(j)
                rhs += w*floor
                for l,c in row:
                    body[l] += w*c
        check(body and min(body.values())>0,'empty row')
        q = tuple(sorted(body.items())),rhs
        tag = (site,','.join(map(str,ids)) or '-',hub if hub is not None else '-',
               base,full,','.join(map(str,price)),terms(body),rhs)
        return q,tag

    def reduce(self,ids,hub,i,target):
        """Block deletion, then individual deletion, preserves the desired conclusion."""
        cur = ids
        width = 1 << (len(ids).bit_length()-1)
        while width:
            for j in range(len(cur)-1,-1,-width):
                start = max(0,j-width+1)
                if hub in cur[start:j+1]:
                    continue
                keep = cur[:start]+cur[j+1:]
                v = self.floor(keep,hub)
                if v is None or (i and v[self.index[i]]>=target):
                    cur = keep
            width //= 2
        return cur

    def discover(self,point):
        by_group = {}
        for j,g in self.options.items():
            body,rhs = self.a.event(j)
            slack = sum(point.get(i,0)*v for i,v in body)-UNIT*rhs
            check(slack>=0,'negative event slack')
            if slack<UNIT and g and 0 not in g:
                by_group[g] = min((slack,j),by_group.get(g,(UNIT,j)))
        tight = tuple(sorted(j for d,j in by_group.values() if d==0))
        proposals = set()

        def scan(ids,hub,penalty,depth):
            floors = self.floor(ids,hub)
            if floors is None:
                proposals.add((0,self.reduce(ids,None,0,1),None))
                return
            for i,b,h in zip(self.sites,self.base,floors,strict=True):
                if h<=b or point.get(i,0)+(h-b)*penalty>=UNIT*h:
                    continue
                keep = self.reduce(ids,hub,i,h) if depth else ids
                proposals.add((i,keep,hub))
        # One cheap separator at the whole current face.
        if tight:
            scan(tight,None,0,True)
        # Tightness of one further event can force extra clades. Explore its
        # alternatives jointly with all the other zero-slack observations.
        forced = self.closure(tight)
        if forced is not None and not proposals:
            bad = self.a.kills(forced)
            tested = set()
            for g,(slack,j) in sorted(by_group.items(),key=lambda z:(z[1][0],len(z[0]),z[1][1])):
                future = tuple(sorted({o&~forced for o in g if not o&bad}))
                if 0 in future or len(future)>12 or future in tested:
                    continue
                tested.add(future)
                ids = tuple(sorted(set(tight)|{j}))
                if not future:
                    proposals.add((0,self.reduce(ids,None,0,1),None))
                else:
                    scan(ids,j,slack,True)
                if len(proposals)>=12 or len(tested)>=80:
                    break
        # Add unconditional unary floors as well.
        for i,b in zip(self.sites,self.base,strict=True):
            if b>self.c.paid.get(i,0):
                yield (((i,1),),b),(i,'-','-',b,b,0,f'{i}=1',b)
        for i,ids,hub in sorted(proposals,key=lambda q:(q[0],q[1],str(q[2]))):
            if not ids:
                continue
            q,tag = self.prove(i,ids,hub)
            if sum(point.get(j,0)*k for j,k in q[0])<q[1]*UNIT:
                yield q,tag

    def replay(self,row):
        i = int(row['site'])
        ids = tuple(map(int,row['events'].split(','))) if row['events']!='-' else ()
        hub = int(row['hub']) if row['hub']!='-' else None
        if ids:
            q,tag = self.prove(i,ids,hub,audit=True)
        else:
            b,h = self.verify((),None,i)
            check(h==b and h>self.c.paid.get(i,0),'weak unary')
            q,tag = (((i,1),),b),(i,'-','-',b,b,0,f'{i}=1',b)
        check(tuple(map(str,tag))==tuple(row[k] for k in CUT.split()[2:]),'wrong support cut')
        return q
