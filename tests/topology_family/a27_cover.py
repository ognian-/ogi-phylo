"""One-step prospective forecasts and two-row purchases on the signed local menu."""
import numpy as np
from a19_repack import check
from a20_separate import UNIT
from a26_cover import point,scaled,top,RIDGE
from a26_modes_dormant import motion

LIMIT = 6
ARMS = ("append","direct2","margin","temporal","gated")
PREDICTORS = ("margin","temporal","trend","site","peak")


def residual(history,norm):
    """Residualized local changes in efficacy. Each column is a past transition."""
    h = np.maximum(0,np.stack(history,axis=1))
    w = 0.5**np.arange(len(history)-1,-1,-1)
    r = np.diff(h,axis=1)*np.sqrt(w[1:])
    x = np.column_stack((np.ones(len(norm)),np.log(norm),h[:,0]))
    return r-x@np.linalg.lstsq(x,r,rcond=1e-10)[0] if r.size else r


class Market:
    def __init__(self,b,cuts):
        self.b = b
        cols = {k:i for i,k in enumerate(b.copies)}
        self.a = np.zeros((len(cuts),len(cols)),dtype=np.int64)
        self.rhs = np.zeros(len(cuts),dtype=np.int64)
        for j,(body,rhs) in enumerate(cuts):
            # All coordinates of an accepted point are nonnegative and
            # bounded by the cap minus the constant part of the price.
            check(UNIT*max(rhs,253*sum(v for _,v in body))<2**63,"violation overflow")
            self.rhs[j] = rhs*UNIT
            for i,a in body:
                self.a[j,cols[i]] = a
        self.norm = np.linalg.norm(self.a.astype(float),axis=1)
        check(np.all(self.norm>0),"empty body")

    def signed(self,w):
        return (self.rhs-self.a@point(self.b,w))/UNIT/self.norm

    def choose(self,history,paid,arm):
        """Freeze all append forecasts *before* repricing. Never rebuy or drop a row."""
        last = history[-1]
        free = sorted(set(range(len(last)))-set(paid))
        active = [j for j in free if last[j]>0]
        if not active:
            return (),(),{},None
        check(all(last[j]<=0 for j in paid),"infeasible trajectory")
        lead = top(active,scaled(last),1)[0]
        purchase = tuple(sorted((*paid,lead)))
        dormant = [j for j in free if last[j]<=0]
        second = top((j for j in active if j!=lead),scaled(last),1)
        if arm=="direct2" or not dormant:
            backup = second or top(dormant,scaled(last),1)
            return (purchase if arm=="append" else tuple(sorted((*purchase,*backup)))),dormant,{},None

        # The response is conditioned on enforcing all old purchases and
        # the leading row. Dormant partners have not yet been purchased.
        scores = {"margin":last}
        if arm!="margin":
            view = residual(history,self.norm)
            live = np.maximum(0,last)
            scores["temporal"] = last+motion(view,purchase,live)
        if arm=="append":
            scores["trend"] = 2*last-history[max(0,len(history)-2)]
            scores["site"] = last+motion(self.a/self.norm[:,None],purchase,live)
            scores["peak"] = last+np.maximum(0,np.max(history,axis=0))
        picks = {k:top(dormant,scaled(v),8) for k,v in scores.items()}
        if arm=="append":
            return purchase,dormant,picks,None
        method = "temporal" if arm=="gated" else arm
        partner = picks[method][0]
        if arm=="gated" and second and scaled(scores[method])[partner]<=scaled(last)[second[0]]:
            partner = second[0]
        return tuple(sorted((*purchase,partner))),dormant,{},partner


def evaluate(current,candidates,forecasts):
    active = [j for j in candidates if current[j]>0]
    best = max((current[j] for j in active),default=0)
    for name in PREDICTORS:
        ids = forecasts[name]
        hit = int(current[ids[0]]>0)
        eight = int(any(current[j]>0 for j in ids))
        regret = best-max(current[ids[0]],0)
        yield name,ids,len(active),round(UNIT*best),hit,eight,round(UNIT*regret)
