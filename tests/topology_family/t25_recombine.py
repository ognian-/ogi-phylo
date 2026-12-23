"""Post hoc union and intersection of the completed named split menus."""
from collections import defaultdict
from a15_founder import check,proper,tags
from t18_policy import price
from t19_replan import literal_tree
from t24_predict import distribution

FIELDS=("group other left_price right_price left_count right_count left_only_rules right_only_rules "
        "best overlap pooled_price pooled_count new_winners work key")
CONTROLS=("first","no-clock","no-local","no-packet","now","expose","once")


def present(e,menu):
    reachable=set(e.tips)
    for m,(x,y)in sorted(menu):
        if x in reachable and y in reachable:
            reachable.add(m)
    return e.full in reachable


def recombine(e,g,results):
    """Enumerate no leaves of a language. Exact counts use unambiguous rules."""
    left=results["combined"][-1]
    a,A=int(left.row["price"]),int(left.row["count"])
    ledger=[]
    records={}
    samples=defaultdict(set)
    for m in CONTROLS:
        right=results[m][-1]
        b,B=int(right.row["price"]),int(right.row["count"])
        joint=left.menu|right.menu
        common=left.menu&right.menu
        p=min(a,b)
        shared=0
        if a==b and present(e,common):
            score,n,_=price(e,common)
            check(score>=p,"intersection improved")
            if score==p:
                shared=n
        check(shared<=min(A,B),"intersection overflow")
        row=[g,m,a,b,A,B,len(left.menu-common),len(right.menu-common),p,shared]
        try:
            v,n,build,fee=distribution(e,joint)
        except AssertionError as error:
            if str(error)!="winning DP cap":
                raise
            ledger.append([*row,"cap","-","-","-","-"])
            continue
        tree=build(0)
        check(price(e,joint)[:2]==(v,n)and v<=p and literal_tree(tree)<=joint and
              e.score(tree)==v,"invalid pooled solution")
        # At a better score all witnesses are new. At equal score subtract
        # each original winning language exactly once by inclusion-exclusion.
        old=(A if a==v else 0)+(B if b==v else 0)-(shared if p==v else 0)
        check(n>=old,"lost winners")
        key=tree.key.hex()
        samples[v].add(proper(tree))
        records[key]=[g,key,v,tags(proper(tree))]
        ledger.append([*row,v,n,n-old,fee,key])
    e.verify(samples)
    return ledger,list(records.values())
