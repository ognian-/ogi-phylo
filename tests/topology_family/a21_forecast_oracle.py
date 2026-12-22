"""One d10 signed domain. Restore all indexed pair conflicts before judging triples."""
from bisect import bisect_left
from itertools import combinations
from a19_repack import check
from a19_repack_check import verify
from a19_repack_rows import CAP, Conditions, terms, parse_terms
from a20_allpairs import violated
from a20_coherence import coherent, literal
from a20_separate import cut, UNIT, primal, verify_primal

FIELDS = ("parent box piece path stage rounds pivots comparisons new_edges "
          "numerator denominator strict packing clauses witness")


def encode(clauses):
    return ";".join(",".join(map(str,c)) for c in clauses) or "-"


def decode(text):
    clauses = [] if text=="-" else [tuple(map(int,c.split(","))) for c in text.split(";")]
    check(len(set(clauses))==len(clauses) and encode(clauses)==text,"duplicate or noncanonical cut")
    return clauses


def row(atlas, ids):
    return cut(atlas,ids) if len(ids)==2 else coherent(atlas,ids)


class Domain:
    """The LP uses excesses over singleton floors with all multiplicities intact."""
    def __init__(self, atlas, signs):
        self.atlas = atlas
        self.bank = atlas.b
        self.cond = Conditions(self.bank,*signs[:2])
        self.cond.strengthen()
        self.options = {}
        self.conflicts = {}
        self.status = {}
        self.paid = set()
        self.pair_rows = []
        self.space = {j:atlas.event(j) for j in atlas.groups}
        self.valid = {}

    def live(self, j):
        if j not in self.options:
            self.options[j] = [x for x in self.atlas.groups[j] if not x & self.cond.drop]
        return self.options[j]

    def disjoint(self, i, j):
        pair = min(i,j),max(i,j)
        if pair not in self.conflicts:
            self.conflicts[pair] = all(all(self.atlas.kills(x)&y for y in self.live(j))
                                       for x in self.live(i))
        return self.conflicts[pair]

    def classify(self, ids):
        if ids in self.status:
            return self.status[ids]
        self.status[ids] = result = self._classify(ids)
        return result

    def _classify(self, ids):
        groups = sorted(map(self.live,ids),key=len)
        if not groups[0]:
            return "dead"
        if any(self.disjoint(i,j) for i,j in combinations(ids,2)):
            return "pair"
        a,b,c = groups
        # Each pair can be tight. Require that their full join be empty.
        for x in a:
            bad = self.atlas.kills(x)
            good = [z for z in c if not z & bad]
            for y in b:
                if not y & bad and any(not z & self.atlas.kills(y) for z in good):
                    return "joined"
        return "shared"

    def gaps(self, point):
        return {j:sum(point.get(i,0)*c for i,c in body)-UNIT*rhs
                for j,(body,rhs) in self.space.items()}

    def separate(self, point):
        """Use one counterexample to compatibility when possible, cache the hard comparisons."""
        gap = self.gaps(point)
        check(min(gap.values()) >= 0,"negative block slack")
        low = sorted((s,j) for j,s in gap.items() if s < UNIT)
        values = [s for s,j in low]
        first = {}
        for _,j in low:
            check(self.live(j),"impossible tight event")
            first[j] = self.live(j)[0]
        pairs = []
        tests = 0
        for index,(s,i) in enumerate(low):
            if 2*s >= UNIT:
                break
            stop = bisect_left(values,UNIT-s)
            tests += stop-index-1
            bad = self.atlas.kills(first[i])
            for _,j in low[index+1:stop]:
                if first[j]&bad and self.disjoint(i,j):
                    pairs.append((min(i,j),max(i,j)))
        return sorted(pairs),tests

    def solve(self, head, offers):
        """Add violated pair rows until a strict dual or an all-pairs feasible point."""
        from a19_repack_fit import Fit
        f = Fit(self.bank,"trees")
        ids = list(self.pair_rows)+sorted(offers)
        if ids:
            f.add([row(self.atlas,q) for q in ids])
        comparisons = new_edges = 0
        while True:
            num,den,w = f.fit(self.cond)
            strict = num>CAP*den
            witness = "-"
            if strict:
                break
            witness = primal(self.bank,self.cond,f.point,f.rows)
            check(witness!="-",f"ambiguous LP endpoint {head}")
            pairs,work = self.separate(parse_terms(witness))
            comparisons += work
            if not pairs:
                break
            check(not set(pairs).intersection(ids),"repeated separation")
            f.add([cut(self.atlas,e) for e in pairs])
            ids.extend(pairs)
            new_edges += len(pairs)
        values = (*head,f.calls,f.pivots,comparisons,new_edges,num,den,int(strict),
                  terms(w),encode(ids),witness)
        return dict(zip(FIELDS.split(),map(str,values),strict=True))

    def verify(self, head, offers, r):
        check(list(r.values())[:5]==list(map(str,head)),"wrong signed LP address")
        clauses = decode(r["clauses"])
        fixed = list(self.pair_rows)+sorted(offers)
        check(clauses[:len(fixed)]==fixed and len(clauses)==len(fixed)+int(r["new_edges"]),
              "wrong purchased rows")
        check(all(len(q)==2 and q[0]<q[1] and set(q)<=self.space.keys()
                  for q in clauses[len(fixed):]),"unknown pair row")
        check(int(r["rounds"])>0 and int(r["pivots"])>=0 and int(r["comparisons"])>=0,
              "bad work receipt")
        cuts = [row(self.atlas,q) for q in clauses]
        used = set()
        for j in parse_terms(r["packing"]):
            k = j-len(self.bank.rows)
            if k<0:
                continue
            check(k<len(clauses),"foreign multiplier")
            q = clauses[k]
            if len(q)==3:
                check(q in offers,"unbought triple")
                used.add(q)
            if q in self.paid:
                continue
            if len(q)==2:
                check(self.atlas.conflict(self.cond,*q),"unlicensed pair")
            else:
                literal(self.atlas,self.cond,q)
            self.paid.add(q)
        strict = verify(self.bank,self.cond,r,len(self.bank.rows),cuts)
        if strict:
            check(r["witness"]=="-" and (not offers or used),"wrong strict attribution")
            return True,frozenset(used)
        point = verify_primal(self.bank,self.cond,r["witness"],cuts)
        # Recheck with the A20 integer separator, independent of the cached
        # generation path. This includes every pair, even ungenerated ones.
        if r["witness"] not in self.valid:
            check(not violated(self.atlas,self.cond,point),"missing pair")
            self.valid[r["witness"]] = self.gaps(point)
        return False,self.valid[r["witness"]]

    def test(self, parent, key, stage, offers, stream):
        head = (parent,*key,stage)
        if stream.fit:
            r = self.solve(head,offers)
            stream.writer.writerow(r.values())
        else:
            r = next(stream.rows)
        strict,certificate = self.verify(head,offers,r)
        if stage=="pairs":
            self.pair_rows = decode(r["clauses"])
        return strict,certificate,r


def supports(certificate, offers):
    strict,proof,_ = certificate
    if strict:
        return proof<=offers
    return all(sum(proof[j] for j in ids) >= UNIT for ids in offers)
