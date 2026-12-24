"""Literal tests of signed triple recovery, truncation and projected credits."""
from collections import Counter

from a19_d2_small import all_trees,literal
from a24_d2 import PALETTE
from a29_d2 import check,score,recover
from a29_d2_exchange import payment,restore


def main():
    # The seven core observations span the pure chain. The eighth is
    # exceptional and may lie anywhere in the unrooted resolution.
    core = [PALETTE[j] for j in (0,0,1,2,3,3,1)]
    codes = ((3,2,1),(2,2,1),(2,2,3),(3,2,3),(2,3,1),(3,3,3))
    def mark(k,col):
        return tuple(sum(1<<j for j,t in enumerate(core+[codes[k]]) if t[col]==v)
                     for v in (1,2))
    marks = [[mark(k,col) for col in range(3)] for k in range(len(codes))]
    raw = [Counter() for k in codes]
    full,projected = Counter(),Counter()
    changed = Counter()
    seen = 0
    for inner in all_trees(127,set()):
        seen += 1
        tree = inner,7
        cuts = set()
        scores = [tuple(literal(tree,l,r,cuts)[0] for l,r in m) for m in marks]
        t,x,y,a,w,r = scores
        check(all(min(m)>=1 for m in scores),'trivial test')
        # The identities must hold for this individual resolution, including
        # all named cut and ban labels, before any coefficient cancellation.
        check(sorted((t,(y[0],y[1],y[2]+1)))==sorted((x,(a[0],a[1],a[2]+1))),
              '321 identity')
        check(sorted((w,(a[0]+1,a[1],a[2]+1)))==sorted((x,(r[0]+1,r[1],r[2]+1))),
              '231 identity')
        changed['321'] += t!=a
        changed['231'] += w!=r
        changed['false'] += score(t)==0 and score(x)>0
        # Two optional refunds may each have alternative displays.
        v = int(bool(cuts&{3,7}))
        u = v+int(bool(cuts&{12,28}))+int(bool(cuts&{48,112}))
        ban = bool(cuts&{23,39})
        for hist,q in zip(raw,scores):
            hist[32 if ban else u,*q] += 1
        if not ban:
            full[u,*t] += 1
            projected[v,*t] += 1
    for (u,*q),v in full.items():
        check(v<=sum(projected[u-i,*q] for i in range(3)),'transport missed a resolution')
    for budget in range(3):
        def clip(tab,charge):
            return Counter({k:v for k,v in tab.items() if charge(*k[1:])<=budget})
        t,x,y,a,_,_ = [clip(tab,lambda *q:score(q)) for tab in raw]
        check(recover(x,y,a,budget)==t,'clipped 321')
        _,x,_,a,w,r = [clip(tab,payment) for tab in raw]
        check(restore(x,a,r,budget)==w,'clipped 231')
    check(seen==10395 and min(changed.values())>0,'empty controls')
    print('trees',seen,'changed 321',changed['321'],'changed 231',changed['231'],
          'false zero-slack rejections',changed['false'])


if __name__=='__main__':
    main()
