"""An affordable historical graft under the incoming physical exterior."""
from collections import Counter
from dataclasses import dataclass
from hashlib import sha256

from a15_founder import check,nodes
from t19_replan import literal_tree

NONE=frozenset()


@dataclass
class Proposal:
    gain:int
    rights:frozenset
    work:int
    row:list


def forecast(e,incoming,donors,active,room,mode):
    """Offer one named clade to its exact outside, including the reference.

    The 'trim' rule stops at the first receiving descendant. The whole
    control also imports all internal alternatives of that old subtree.
    Neither consults a merged-grammar chart or a future donor.
    """
    check(0<room<=16 and mode in ("trim","whole"),"invalid trigger")
    inside={}
    above={}
    for v in nodes(incoming):
        inside[v.mask]=v
        if v.left:
            above[v.left.mask]=v.mask,v.right
            above[v.right.mask]=v.mask,v.left
    width=len(e.columns)
    words=(e.n+63)//64
    cost=Counter()
    outside={e.full:(e.fitch.leaves[0],0)}
    def exterior(m):
        if m not in outside:
            p,s=above[m]
            f,x=exterior(p)
            t,d=e.fitch.join(f,s.profile)
            cost["joins"]+=1
            outside[m]=t,x+s.cost+d
        return outside[m]
    start=e.score(incoming)
    best=None
    seen=set()
    reuse={}
    for origin,history in enumerate(donors):
        state={}
        for u in reversed(list(nodes(history))):
            cost["scanned"]+=1
            if not u.left:
                state[u.mask]=u,NONE
                continue
            left,right=(u.left.mask,u.right.mask)
            children=[]
            needed=NONE
            for m in (left,right):
                if mode=="trim" and m in inside:
                    sub,portion=inside[m],NONE
                else:
                    sub,portion=state[m]
                children.append(sub)
                cost["copies"]+=len(portion)
                needed=needed|portion
            rule=u.mask,(left,right)
            if rule not in active:
                needed=needed|{rule}
            x,y=children
            if (x.key,y.key)==(u.left.key,u.right.key):
                item=u
            else:
                token=x.key,y.key
                if token not in reuse:
                    reuse[token]=e.join(x,y)
                    cost["joins"]+=1
                item=reuse[token]
            state[u.mask]=item,needed
            if not needed or len(needed)>room or u.mask not in inside or item.key in seen:
                continue
            seen.add(item.key)
            label,rest=exterior(u.mask)
            _,extra=e.fitch.join(item.profile,label)
            cost["joins"]+=1
            price=item.cost+rest+extra
            gain=start-price
            cost["positive"]+=int(gain>0)
            token=-gain,len(needed),origin,u.mask
            if best is None or token<best[0]:
                best=token,item,needed,label,rest
    # Charge all scans, missing-rule copies, and every site-wise join,
    # including work on candidates discarded before comparison.
    work=(cost["joins"]+1)*width+(cost["scanned"]+cost["copies"])*words
    if best is None:
        gain=-999
        selected=NONE
        descriptor=["-"]*6
    else:
        (neg,_,origin,m),u,selected,mask,offset=best
        gain=-neg
        chosen=u
        while chosen.mask!=e.full:
            _,s=above[chosen.mask]
            chosen=e.join(chosen,s)
        # Reconstruct the predicted full tree as an audit, after ranking.
        check(literal_tree(chosen)-active==selected and e.score(chosen)==start-gain,
              "physical outside mismatch")
        descriptor=[origin,format(m,"x"),u.key.hex(),chosen.key.hex(),offset,
                    sha256(format(mask,"x").encode()).hexdigest()]
    head=[mode,start,len(seen),cost["positive"],gain,len(selected),work,
          cost["joins"],cost["scanned"],cost["copies"]]
    return Proposal(gain,selected,work,head+descriptor)
