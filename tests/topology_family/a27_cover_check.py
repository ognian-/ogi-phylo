"""Small independent checks on dormant forecasts and integer branch replay."""
from types import SimpleNamespace
import numpy as np
from a19_repack import check
from a19_repack_rows import DEN
from a20_separate import UNIT
from a26_cover import RIDGE,scaled,top
from a26_lift_reserve import BRANCH
from a27_cover import ARMS,PREDICTORS,Market,residual,evaluate
from a27_lift_reserve import attempt


def controls():
    bank = SimpleNamespace(base=627,copies={1:1,2:1},rows=[(((1,1),(2,1)),2)])
    x = Market(bank,[(((1,1),(2,j)),3) for j in range(1,8)])
    expected = (3-np.arange(1,8))/np.sqrt(1+np.arange(1,8)**2)
    check(np.allclose(x.signed("2="+str(UNIT)),expected),"wrong signed margins")
    rng = np.random.default_rng(2702)
    for rep in range(64):
        h = [rng.random(7),rng.random(7),rng.random(7)]
        h[-1][[0,2,4,6]] *= -1
        buy,free,pred,_ = x.choose(h,(0,),"append")
        check(len(buy)==2 and free==[2,4,6] and 0 in buy,"wrong support")
        m = residual(h,x.norm)
        # Compare the forecast to an independent solve in *column* space.
        j = list(buy)
        u = m[j]
        coeff = np.linalg.solve(u.T@u+RIDGE**2*np.eye(2),u.T@np.maximum(0,h[-1][j]))
        order = top(free,scaled(h[-1]-m@coeff),8)
        check(order==pred["temporal"],"different ridge projection")
        pair = x.choose(h,(0,),"temporal")[0]
        check(pair==tuple(sorted((*buy,order[0]))),"forecast and purchase disagree")
        for arm in ARMS:
            ids = x.choose(h,(0,),arm)[0]
            check(set(buy)<=set(ids) and len(ids)==len(set(ids)),"unpaid or duplicated purchase")
    pred = {k:(1,0) for k in PREDICTORS}
    check(all((arrivals,h1,h8,loss)==(1,0,1,UNIT)
              for _,_,arrivals,best,h1,h8,loss in evaluate(np.array([1.,-.5]),[0,1],pred)),
          "wrong arrival loss")
    check(all(not x.choose([-np.ones(7)],(),arm)[0] for arm in ARMS),"nonempty exhausted arm")

    s = SimpleNamespace(b=bank,c=SimpleNamespace(raised=set(),perfect=set(),paid={}),
                        k=(1,1,"p"),active=set(),cuts=[])
    def node(path,i,num,raw):
        return dict(zip(BRANCH.split(),map(str,(1,*s.k,"toy",path,i,0,0,num,raw,0,"-")),strict=True))
    root = node("0",1,627*DEN,"-")
    left = node("0L",0,629*DEN,"0="+str(DEN))
    right = left|{"branch":"0R"}
    def close(stream):
        return attempt(1,1,s,"toy",[],3,iter(stream),False)[-1]
    check(close([root,left,right]),"valid partition rejected")
    check(not close([root,left,root|{"branch":"0R","split":0,"numerator":628*DEN}]),"weak child credited")
    bad = [[root,left,right|update] for update in ({"branch":"0L"},{"numerator":630*DEN},
           {"packing":"1=1"},{"bonus":"1"},{"circuits":"2,1,1"})]
    bad.append([root|{"through":"1"},left,right])
    for candidate in bad:
        try:
            close(candidate)
        except AssertionError:
            continue
        raise AssertionError("invalid branch accepted")
    print("64 ridge and pairing checks, exhausted arm, weak child and",len(bad),"invalid branch checks")


if __name__=="__main__":
    controls()
