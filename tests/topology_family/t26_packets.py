"""Enumerate the T24 neutral grafts in exactly the original order; bill each prefix."""
from collections import Counter
from a15_founder import check,nodes
from t19_replan import literal_tree
from t24_predict import contexts,EMPTY


def offers(e,t,history,menu):
    """Offer one complete neutral graft or a union of disjoint neutral grafts."""
    cost=Counter()
    inside,exterior=contexts(e,t,cost)
    rows=[]
    seen=set()
    score=e.score(t)
    for i,donor in enumerate(history):
        for trim in (True,False):
            state={}
            for u in reversed(list(nodes(donor))):
                cost["scans"]+=1
                if not u.left:
                    state[u.mask]=u,EMPTY
                    continue
                need=EMPTY
                sub=[]
                for c in (u.left,u.right):
                    v,b=(inside[c.mask],EMPTY) if trim and c.mask in inside else state[c.mask]
                    need=need|b
                    cost["copies"]+=len(b)
                    sub.append(v)
                rule=(u.mask,(u.left.mask,u.right.mask))
                if rule not in menu:
                    need=need|{rule}
                x,y=sub
                if (x.key,y.key)==(u.left.key,u.right.key):
                    v=u
                else:
                    v=e.join(x,y)
                    cost["joins"]+=1
                state[u.mask]=v,need
                if not need or len(need)>4 or u.mask not in inside or v.key in seen:
                    continue
                seen.add(v.key)
                f,w=exterior(u.mask)
                _,d=e.fitch.join(v.profile,f)
                cost["joins"]+=1
                if v.cost+w+d==score:
                    rows.append((v,need,f"{i}/{'trim' if trim else 'whole'}/{u.mask:x}"))
    rows.sort(key=lambda r:(-len(r[1]),r[2]))
    def packs(j,m,need,items):
        if len(need)==4:
            yield need,items
            return
        for k in range(j,len(rows)):
            v,p,r=rows[k]
            cost["scans"]+=1
            if len(p)+len(need)<=4 and not v.mask&m:
                yield from packs(k+1,v.mask|m,need|p,items+[(v,r)])
    options=[]
    previous=set()
    def bill():
        return ((1+cost["joins"]+cost["joined"])*len(e.columns)+
                (cost["scans"]+cost["copies"])*((e.n+63)//64))
    for j,(rights,items)in enumerate(packs(0,0,EMPTY,[])):
        if j>=64:
            break
        replace={v.mask:v for v,r in items}
        def edit(x):
            cost["scans"]+=1
            if x.mask in replace:
                return replace[x.mask]
            if not x.left:
                return x
            a,b=edit(x.left),edit(x.right)
            if a is x.left and b is x.right:
                return x
            cost["joins"]+=1
            return e.join(a,b)
        alt=edit(t)
        cost["joined"]+=1
        if e.score(alt)==score:
            check(literal_tree(alt)-menu==rights,"bad neutral packet")
            if rights not in previous:
                previous.add(rights)
                where=",".join(r for v,r in items)
                options.append((rights,where,alt.key.hex(),bill()))
                if len(options)==8:
                    break
    return options,bill()
