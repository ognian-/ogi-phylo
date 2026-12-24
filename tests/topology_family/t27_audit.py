"""Reconstruct fixed draws and bank menus from physical T27 receipts."""
from collections import Counter
from functools import reduce
from operator import and_
from a15_founder import check
from a15_founder_native import read
from t18_policy import price
from t19_replan import merged
from t20_menu import encode
from t22_audit import physical,native
from t25_audit import same
from t26_audit import check_cost,check_donor,receipt,COST,intersect
from t26_branches import draws,DRAW
from t26_live import EMPTY,SEATS
from t27_depth import verify
from t27_search import CHECKPOINTS,FIELDS,ROLLOUT,caps

VIEW="panel group requested probes"
DEPTH=VIEW+(" base base_count pending extras side_price side_count common pooled pooled_count "
            "recombined first_gain min_at_best must through4 through5 extra_min extra_trees "
            "degree_work pooled_work")
CHOICE=VIEW+(" offer cap used quote chart audit_chart price count min_bits max_bits "
             "pooled_common capacity_count all_retained withdrawn key rights")
CHECK=VIEW+" offer index alone count without count_without pool_without pool_count_without mandatory"
COEFFICIENTS=VIEW+" degree price count mandatory possible"


def probe_path(e,out,g,view):
    expected,_=draws(e,g,view)
    same(out/"draw.tsv",DRAW,expected)
    donors={r["source"]:r for r in read(out/"donors.tsv")}
    runs=read(out/"runs.tsv")
    r=view["row"]
    cost=Counter({k:int(r[k])for k in COST})
    path=[(r,view["menu"],view["held"])]
    log=[]
    for i,(draw,job)in enumerate(zip(read(out/"draw.tsv"),runs,strict=True),1):
        prev,active,held=path[-1]
        k=draw["key"]
        check(int(draw["order"])==i and draw["score"]==r["price"] and
              physical(e,draw)<=view["menu"],"draw outside initial population")
        check(job["method"]=="retry"and int(job["wave"])==i,"wrong probe order")
        rec=donors.pop(k)
        rules=check_donor(e,job,dict(key=k,price=draw["score"]),rec)
        next_menu=active|rules
        next_held=held-rules
        chart=native(e,out,"retry",i,{"job":(next_menu,EMPTY,0)})["job"]
        charge=receipt(e,chart,job,next_menu,next_held)
        cost.update(chart=charge,tbr=int(rec["tbr"]),profile=int(rec["profile"]))
        cost["probe"]=int(draw["work"])
        check_cost(job,cost)
        old=int(prev["price"])
        p=int(job["price"])
        check(p<=min(old,int(rec["after"])),"probe regression")
        log.append([g,i,old,rec["after"],old-p,len(rules-(active-held)),
                    len(held&rules),int(old<int(draw["score"]))])
        path.append((job,next_menu,next_held))
    check(not donors,"unused probe proposal")
    same(out/"probes.tsv",ROLLOUT,log)
    return path,log


def review(e,out,key,cur,side,ledger,outputs):
    row,menu,held=cur
    h=key[2]
    base,volume=int(row["price"]),int(row["count"])
    bank=side-menu
    curve,bits,terms,work=verify(e,menu,side)
    check(curve[0][:2]==(base,volume),"lost base")
    for d,(p,n,L,U)in sorted(curve.items()):
        outputs["coefficients"].append([*key,d,p,n,L.bit_count(),U.bit_count()])
    low=min(v[0]for v in curve.values())
    degrees={d:v for d,v in curve.items()if v[0]==low}
    best=min(degrees)
    first=min((d for d,v in curve.items()if v[0]<base),default="-")
    positive=min((d for d in degrees if d),default=None)
    def through(limit):
        return sum(n for d,(p,n,L,U)in degrees.items()if d<=limit)
    total=through(len(bank))
    mandatory=reduce(and_,(v[2]for v in degrees.values()))
    q,k,_=price(e,side)
    common=intersect(e,menu,side,low)[0]if low==base==q else 0
    existing=(volume if low==base else 0)+(k if low==q else 0)-common
    check(0<=existing<=total and (low,total)==price(e,menu|side)[:2],"union count")
    outputs["depth"].append([*key,base,volume,len(held),len(bank),q,k,common,low,total,
            total-existing,first,best,mandatory.bit_count(),through(4),through(5),
            positive or "-",degrees[positive][1]if positive else 0,terms,work])
    bids={m:(menu,bank,d)for m,d in caps(held).items()}
    quotes=native(e,out,"ask",h,bids)
    chosen={m:r[1]for m,r in quotes.items()}
    chosen["full"]=bank
    requests={m:(menu|s,EMPTY,0)for m,s in chosen.items()}
    jobs=native(e,out,"admit",h,requests)
    actions={}
    for m,added in chosen.items():
        union=m=="full"
        installed=menu|added
        pending=held-side if union else held|added
        active,used,p,charge=jobs[m]
        expected,n,_=price(e,installed)
        check(not used and active<=installed and p==expected and len(pending)<=SEATS,
              "admitted chart drift")
        if union:
            d=len(bank)
            fee=0
            check((p,n)==(low,total),"pool mismatch")
        else:
            d=bids[m][2]
            _,_,offered,fee=quotes[m]
            opt=min((v[0],degree)for degree,v in curve.items()if degree<=d)
            check(opt==(offered,len(added)) and p==offered and added<=bank and
                  (p<base)==bool(added),"wrong native price or minimum footprint")
            check(active-menu==added,"witness failed to use paid rights")
        ledger.append([h,m,d,p,len(added),fee,charge,n,encode(added)or"-"])
        # Quote failure leaves the existing chart in place. The independent
        # no-op chart request is an audit bill, never a policy charge.
        pay=charge if union or added else 0
        check(pay or (base,volume)==(p,n),"no-op changed result")
        key_tree=e.read(frozenset(r[0]for r in active if r[0]!=e.full))
        check(e.score(key_tree)==p,"literal score")
        key_name=key_tree.key.hex()if pay else row["key"]
        footprint=sum(bits[r]for r in added)
        required=0
        for j,r in enumerate(sorted(added)if not union else ()):
            only,u,_=price(e,menu|{r})
            without,v,_=price(e,installed-{r})
            minus,w,_=price(e,(menu|side)-{r})
            check(without>p and (minus>low)==bool(mandatory&bits[r]),
                  "withdrawal witness")
            required+=1
            outputs["withdraw"].append([*key,m,j,only,u,without,v,minus,w,int(minus>low)])
        relevant={a:z for a,z in curve.items()if z[0]==p and a<=d}
        # In a capacity-limited quote, the degree is minimal at the price.
        # All witnesses installed by the quote must use exactly that set.
        if not union:
            check(min(relevant)==len(added),"nonminimal footprint")
        mass=sum(z[1]for z in relevant.values())
        check(mass>=n,"purchased more than the accessible language")
        if not union and relevant[len(added)][2]==relevant[len(added)][3]:
            check(n==relevant[len(added)][1],"common footprint mismatch")
        outputs["choice"].append([*key,m,d,len(added),fee,pay,charge-pay,p,n,
            min(relevant),max(relevant),(mandatory&footprint).bit_count(),mass,
            int(n==mass),required,key_name,encode(added)if added and not union else "-"])
        actions[m]=dict(method=m,wave=h,key=key_name,price=p,count=n,rules=len(installed),
                        pending=len(pending),quotes=fee,chart=pay)
    return actions


def checks(e,out,g,view,history,panel,outputs):
    path,log=probe_path(e,out,g,view)
    side=merged(history[-2:])
    ledger=[]
    records={}
    for h in CHECKPOINTS:
        i=min(h,len(path)-1)
        key=[panel,g,h,i]
        records[h]=review(e,out,key,path[i],side,ledger,outputs)
    same(out/"purchases.tsv",FIELDS,ledger)
    if panel=="T26":
        # Deliberately adversarial fixture. The extra five names in group
        # three remain necessary before and after the probes.
        rows=[r for r in ledger if r[1]=="five"]
        check(len({r[-1]for r in rows})==1 and
              [(r[3],r[4],r[7])for r in rows]==[(630,5,24576),(629,5,12288),(629,5,12288)]
              and records[2]["full"]["count"]==42467328,"lost historical case")
    return [r for r,_,_ in path],records,log
