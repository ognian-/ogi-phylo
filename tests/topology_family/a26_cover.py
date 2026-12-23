"""Small exact witnessed covers and chronological conditional response scores."""
import numpy as np
from a19_repack import check, records
from a19_repack_rows import parse_terms
from a20_separate import UNIT
from a25_modes_base import BASE
from a26_lift import history, DONORS

LIMIT = 6
RANK = 12
MISSING = 32
RIDGE = 0.01
# Each arm starts from scratch. In particular no point from another arm
# counts as a constraint or informs this arm's forecasts.
ARMS = {
    "efficacy": ("local","append"),
    "cover": ("local","direct"),
    "temporal": ("local","spectral"),
    "direct+": ("direct","direct"),
    "discovery": ("spectral","direct"),
    "spectral+": ("spectral","spectral"),
    "local-all": ("local","pool"),
    "direct-all": ("direct","pool"),
    "spectral-all": ("spectral","pool"),
    "union": ("all","pool"),
}


def minimum(signatures,prices,full):
    """Exact unit-price cover. Keep actual IDs behind each tied observation.

    The secondary key is the sum of column preferences. For this one
    decision a single best ID per signature suffices. New observations
    force fresh grouping on the original menu.
    """
    best = {}
    for j,m in signatures.items():
        check(0<=m<=full,"wrong observation mask")
        if m and (m not in best or (prices[j],-j)>(prices[best[m]],-best[m])):
            best[m] = j
    dp = {0:(0,0,())}
    visits = 0
    for m,j in sorted(best.items(),key=lambda z:z[1]):
        for key,(n,c,ids) in list(dp.items()):
            visits += 1
            q = key|m
            if q==key:
                continue
            proposed = n+1,c-int(prices[j]),(*ids,j)
            if q not in dp or dp[q]>proposed:
                dp[q] = proposed
    return (dp[full][2] if full in dp else ()),len(best),visits


def point(bank,raw):
    x = parse_terms(raw)
    return np.array([x.get(i,0) for i in bank.copies],dtype=np.int64)


class Historical:
    """Rank-reduced donor displacement covariance, held out by whole original box."""
    def __init__(self,data,bank):
        src = history(data)
        weak = {}
        for r in records(src/"base.tsv",BASE.split()):
            if r["witness"]!="-":
                weak[r["rank"]] = point(bank,r["witness"])
        samples,boxes = [],[]
        for r in records(src/"prices.tsv",DONORS.split()):
            if r["witness"]!="-":
                samples.append((point(bank,r["witness"])-weak[r["rank"]])/UNIT)
                boxes.append(int(r["box"]))
        self.deltas = np.stack(samples)
        self.boxes = np.array(boxes)
        self.cache = {}

    def axes(self,box):
        if box not in self.cache:
            x = self.deltas[self.boxes!=box]
            check(len(x)>RANK,"empty historical holdout")
            c = x-x.mean(axis=0)
            d,u = np.linalg.eigh((c.T@c)/len(x))
            self.cache[box] = len(x),u[:,-RANK:]*np.sqrt(d[-RANK:])
        return self.cache[box]


def scaled(v):
    # Fixed quantization so final floating point ties revert to named IDs.
    return np.rint(v*UNIT).astype(np.int64)


def top(ids,v,k):
    return tuple(sorted(ids,key=lambda i:(-v[i],i))[:k])


class Market:
    def __init__(self,s,r,menu,cuts,prior):
        self.b = s.b
        self.local = tuple(j for j,t in enumerate(menu) if int(t["donor"])==0)
        self.ids = tuple(range(len(cuts)))
        self.columns = {i:j for j,i in enumerate(s.b.copies)}
        self.a = np.zeros((len(cuts),len(self.columns)),dtype=np.int64)
        self.budget = np.zeros(len(cuts),dtype=np.int64)
        for j,(body,rhs) in enumerate(cuts):
            # Every checked column is nonnegative, and an individual site
            # expense never exceeds cap minus the constant floor.
            check(UNIT*max(rhs,253*sum(v for i,v in body))<2**63,"violation overflow")
            self.budget[j] = rhs*UNIT
            for i,v in body:
                self.a[j,self.columns[i]] = v
        self.norm = np.linalg.norm(self.a.astype(float),axis=1)
        check(np.all(self.norm>0),"empty lifted body")
        self.base = self.evaluate(r["witness"])
        check(np.all(self.base>0),"offer already satisfied")
        self.support,self.axes = prior.axes(s.k[0])
        self.responses = (self.a/self.norm[:,None])@self.axes
        # Nominate missing constraints from the entire admissible donor pool.
        # Compare equally wide expansions. The direct nomination sees no
        # donor outcomes. Both see recipient coefficients and current gap.
        direct,spectral,_ = self.scores([self.base],self.ids)
        missing = sorted(set(self.ids)-set(self.local))
        self.nominations = {"direct":top(missing,direct,MISSING),
                            "spectral":top(missing,spectral,MISSING)}
        self.banks = {"all":self.ids,"local":self.local}
        for name,extra in self.nominations.items():
            self.banks[name] = tuple(sorted((*self.local,*extra)))

    def evaluate(self,raw):
        return np.maximum(0,self.budget-self.a@point(self.b,raw))

    def scores(self,history,ids):
        v = np.stack(history,axis=1)/UNIT/self.norm[:,None]
        ages = 0.5**np.arange(len(history)-1,-1,-1)
        urgency = v.max(axis=1)+0.25*(v@ages)
        motion = np.column_stack((self.responses,np.diff(v,axis=1)*np.sqrt(ages[1:])))
        # Remove the part of the displacement explained by row scale,
        # constant level and initial efficacy. Only this menu determines
        # the regression. Inactive columns do not change its scores.
        x = np.column_stack((np.ones(len(self.ids)),np.log(self.norm),v[:,0]))
        k = list(ids)
        motion -= x@np.linalg.lstsq(x[k],motion[k],rcond=1e-10)[0]
        risk = np.sqrt(RIDGE**2+(motion*motion).sum(axis=1))
        return scaled(urgency),scaled(urgency/risk),motion

    def choose(self,method,ids,history,paid):
        direct,spectral,r = self.scores(history,ids)
        signatures = {j:sum(int(h[j]>0)<<i for i,h in enumerate(history)) for j in ids}
        if method=="append":
            # Never repurchase. Every surviving point satisfies all older
            # purchases exactly, so the latest violation is always new.
            current = scaled(history[-1]/UNIT/self.norm)
            extra = top((j for j in ids if history[-1][j]),current,1)
            picked = tuple(sorted((*paid,*extra))) if extra else ()
            count,visits = len(set(signatures.values())-{0}),0
        else:
            picked,count,visits = minimum(signatures,direct if method=="direct" else spectral,
                                        (1<<len(history))-1)
        if picked:
            check(all(any(v[j]>0 for j in picked) for v in history),"incomplete cover")
        return picked,count,visits,r

    def predict(self,last,buy,r):
        # Predict the remaining strongest unpurchased local violation after
        # a ridge projection to zero violations on the chosen set. Use the
        # latest observed violations as the no-displacement benchmark.
        free = [j for j in self.local if j not in buy]
        v = last/UNIT/self.norm
        u = r[list(buy)]
        w = np.linalg.solve(u@u.T+RIDGE**2*np.eye(len(buy)),v[list(buy)])
        forecast = np.maximum(0,v-r@(u.T@w))
        return tuple(top(free,scaled(a),8) for a in (v,forecast))


def assess(market,post,buy,predictions):
    v = market.evaluate(post["witness"])
    scaled_v = scaled(v/UNIT/market.norm)
    free = [j for j in market.local if j not in buy and v[j]>0]
    optimum = max((scaled_v[j] for j in free),default=0)
    score = []
    for q in predictions:
        score.extend((int(bool(q) and v[q[0]]>0),int(any(v[j]>0 for j in q)),
                      optimum-(scaled_v[q[0]] if q else 0)))
    return v,(len(free),*score)
