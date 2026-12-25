"""Close the implications of binary scores under a named edge observation."""
from functools import cache
from itertools import combinations

from a27_joint_edges import compatible
from a28_d2_exchange import clauses
from a29_d2_exchange import source,check
from a34_d2_conflicts import Losses
from a34_d2_trigger import exclusions
from a35_d2_incidence import labels,mandatory


@cache
def implications(n,x,a,b,audit):
    """If both sides are mixed and the score is two, the same
    color supplies a distal set on each side of the attachment.
    """
    if not (a&x and a&~x and b&x and b&~x):
        return ()
    if not audit:
        return tuple(v for i,j,v in clauses(n,x,a,b))
    full = (1<<(n+1))-1
    choices = []
    for color in (a,b):
        forced = set()
        for part in (x,x^full):
            y = color&part
            if min(y.bit_count(),n+1-y.bit_count())>1:
                forced.add(y^full if y>>n else y)
        choices.append(frozenset(forced))
    return choices


def closure(n,initial,banned,marks,audit):
    """Branch on an unsatisfied disjunction until none remain.
    A newly required edge can itself impose another disjunction.
    Audit scans in the reverse order, orienting cuts independently.
    """
    todo = [frozenset(initial)]
    seen = set()
    solutions = []
    while todo:
        have = todo.pop()
        if have in seen or have&banned or any(s<=have for s in solutions):
            continue
        seen.add(have)
        if audit:
            if any((x&y) not in (0,x,y) for x,y in combinations(have,2)):
                continue
        elif not all(compatible(x,y) for x,y in combinations(have,2)):
            continue
        def unmet():
            for x in sorted(have,reverse=audit):
                for a,b in (reversed(marks) if audit else marks):
                    choices = implications(n,x,a,b,audit)
                    if choices and not any(g<=have for g in choices):
                        return choices
            return ()
        gaps = unmet()
        if gaps:
            todo.extend(have|g for g in gaps)
        else:
            solutions = [s for s in solutions if not have<s]+[have]
    return solutions


def force(p,yes,no,flag,signature,audit,slot=11):
    """Status 0 tests the cap of two; 1, 2 and 3 record an
    exact single change, two changes, or a score above two.
    """
    full = (1<<(p.n+1))-1
    check([m['remove']for m in p.axes]==[[574],[1042],[163,771,783,898],[1179]],
          'changed price sites')
    projections = [tuple(m['mark'][1:]) for m in p.axes]
    a,b = projections[0]
    check((a|b)^full==1<<slot and not (a&b),'wrong 574 ambiguity')
    possible = set()
    for bit in (0,1) if flag else (0,):
        projections[0] = (a|(1<<slot),b) if bit else (a,b|(1<<slot))
        have,avoid = set(yes),set(no)
        marks = []
        for (r,s),code in zip(projections,signature):
            check(r|s==full and not r&s and min(r.bit_count(),s.bit_count())>1,
                  'not a nontrivial binary projection')
            x = s if r>>p.n else r
            if code==1:
                have.add(x)
            elif code:
                avoid.add(x)
            if code in (0,2):
                marks.append((r,s))
        for group in closure(p.n,have,avoid,marks,audit):
            possible.add((tuple(sorted(group)),tuple(sorted(avoid))))
    return sorted(possible)


def signature(scores):
    i,j,t,r = scores
    return tuple(min(3,x) for x in (j,t,r,i))


def direct_cover(offers,mandatory,edges,amount):
    """Check all compatible loss choices with explicit vertex sets.
    A matching suffices when it already proves the requested debit.
    Otherwise every cover has to use an endpoint of a chosen edge.
    """
    @cache
    def enough(graph,need):
        if need<=0:
            return True
        if len(graph)<need:
            return False
        disjoint = set()
        left = need
        for edge in graph:
            if disjoint.isdisjoint(edge):
                disjoint.update(edge)
                left -= 1
                if not left:
                    return True
        return all(enough(frozenset(e for e in graph if v not in e),need-1)
                   for v in set(min(graph)))

    names = sorted(offers)
    def visit(start,used,cuts,graph,forced):
        needed = used+amount-len(forced)
        if needed>0:
            residual = frozenset(e for e in graph if forced.isdisjoint(e))
            check(enough(residual,needed),'unpaid receiver debit')
        count = 1
        for j in range(start,len(names)):
            for x,pairs,must in offers[names[j]]:
                if all((x&y) in (0,x,y) for y in cuts):
                    count += visit(j+1,used+1,cuts+(x,),graph.union(*pairs),forced|must)
        return count
    seen = visit(0,0,mandatory,edges,set())
    enough.cache_clear()
    return seen


class Proofs:
    """Issue proof keys before running the expensive receiver oracle.
    The key retains both positive and negative observations. Each
    compatible completion must pay the claimed lower bound.
    """
    def __init__(self,data):
        self.data = data
        self.p,self.plans = source(data)
        self.index = {}
        self.charges = {}
        self.pairs = {}

    def add(self,flag,trigger,yes,no,code):
        key = flag,trigger,tuple(sorted(yes)),tuple(sorted(no)),code
        if key not in self.index:
            self.index[key] = len(self.index)+1
        return self.index[key]

    def pairs_for(self,arm):
        if arm in self.pairs:
            return self.pairs[arm]
        flag = int(arm=='v11')
        yes,no = mandatory(self.data,'11',0,1)
        no |= exclusions(self.data)[0][flag]
        observed = labels(self.data,arm)
        rows = []
        for i,j in combinations(range(len(observed)),2):
            x,y = observed[i],observed[j]
            ident = self.add(flag,1,yes|{x,y},no,(0,0,0,0))
            rows.append(((1<<i)|(1<<j),x,y,ident))
        self.pairs[arm] = rows
        return rows

    def request(self,arm,tag,side,trigger,mask,scores):
        flag = int(arm[0] in 'kv')
        yes,no = mandatory(self.data,tag,side,trigger)
        if arm[0] in 'uv':
            check((tag,side,trigger)==('11',0,1),'out of scope exclusion')
            no |= exclusions(self.data)[0][flag]
        observed = labels(self.data,arm)
        check(mask>>len(observed)==0,'unknown observed edge')
        for j,x in enumerate(observed):
            (yes if mask>>j&1 else no).add(x)
        return self.add(flag,trigger,yes,no,signature(scores))

    def solve(self,receipt=None):
        audit = receipt is not None
        tests = {}
        universe = set()
        for key,ident in self.index.items():
            flag,trigger,yes,no,code = key
            tests[ident] = force(self.p,yes,no,flag,code,audit)
            for cuts,absent in tests[ident]:
                universe.update(cuts)
        losses = Losses(self.data,sorted(universe))
        # Index each physical split once. Some of the absent
        # splits never occur as required receiver-graph seeds.
        names = set(universe)
        for flag,trigger,yes,no,code in self.index:
            names.update(yes)
            names.update(no)
        labels = {x:i for i,x in enumerate(sorted(names))}
        def render(cuts):
            return hex(sum(1<<labels[x] for x in cuts))
        edges = [(i,hex(x)) for x,i in labels.items()]
        rows,proofs = [],[]
        issued,pricing = {},{}
        for key,ident in self.index.items():
            flag,trigger,yes,no,code = key
            allowed = tests[ident]
            receipts = []
            best = 5
            for cuts,absent in allowed:
                missing = frozenset(losses.splits.intersection(absent))
                combo = cuts,missing,trigger
                if combo not in issued:
                    # A required edge affects this minimization only
                    # through its receiver graph and the alternatives it
                    # makes unavailable. Preserve a witness for each
                    # resulting problem and replay its reduction.
                    graph,real = losses.inputs(cuts,missing)
                    if audit:
                        usable = frozenset(x for offers in real.values() for x,_,_ in offers
                                           if all(x&y in (0,x,y) for y in cuts))
                    else:
                        usable = frozenset(x for x in losses.splits-missing
                                           if all(compatible(x,y) for y in cuts))
                    task = graph,usable,trigger
                    index = len(proofs)+1
                    if task not in pricing:
                        if audit:
                            row = receipt[len(proofs)]
                            extra = int(row['extra'])
                            check(0<=extra<=5,'invalid surplus')
                            required = (extra+2*trigger if extra else 0)
                            count = direct_cover(real,cuts,graph,required)
                        else:
                            value,count = losses.solve(cuts,missing)
                            extra = max(0,min(5,value-2*trigger))
                        pricing[task] = index,extra,count
                    representative,extra,count = pricing[task]
                    issued[combo] = (index,extra)
                    proofs.append((index,render(cuts),render(missing),trigger,extra,count,
                                   representative))
                index,extra = issued[combo]
                receipts.append(index)
                best = min(best,extra)
            self.charges[ident] = best
            rows.append((ident,flag,trigger,render(yes),render(no),''.join(map(str,code)),
                         ','.join(map(str,receipts)) or '-',best))
        pairs = [(arm,hex(x),hex(y),int(compatible(x,y)),key,self.charges[key])
                 for arm in sorted(self.pairs) for mask,x,y,key in self.pairs[arm]]
        return {'statements':rows,'proofs':proofs,'pairs':pairs,'edges':edges}
