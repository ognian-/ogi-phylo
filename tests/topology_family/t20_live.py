"""Prospective paired omissions on the identical donor stream.

At +4 adopt a physical witness, carry it in one of the three active slots
and admit the same payload at +8. Use the same exhaustive strict NNI
descent on every resulting witness, charging through the flat scan.
"""
from argparse import ArgumentParser
from collections import Counter, defaultdict
from pathlib import Path
from random import Random

from a15_founder import check, nodes, proper, table, tags
from a15_founder_native import digest, read
from t17_founder_starts import assignments
from t18_policy import price
from t19_native import batch
from t19_replan import carry, literal_tree, merged
from t20_menu import Alignment, decode, encode, PINS, SETS, records

ALL=("base","a","b","both")


def reservations(tool,e,out,tag,prefix,receipt):
    active=merged(prefix[-1][:3])
    prior=frozenset.union(*(merged(f)for f in prefix))-active
    r,tree,missing=batch(tool,out/"native",tag+"-reserve",[(e,active,prior,16)])[0]
    check(tree and missing<=prior,"unavailable native reservation")
    # Keep whole connected components whenever two are available. If
    # there is only one, its cut is a structural dependency control.
    parts=[]
    pieces=dict(missing)
    children={z for x in pieces.values() for z in x}
    for root in sorted(pieces.keys()-children):
        stack=[root]
        comp=set()
        while stack:
            m=stack.pop()
            comp.add((m,pieces[m]))
            stack.extend(x for x in pieces[m] if x in pieces)
        parts.append(frozenset(comp))
    if len(parts)>=2:
        halves=[set(),set()]
        for comp in sorted(parts,key=lambda p:(-len(p),sorted(p))):
            min(halves,key=len).update(comp)
        a,b=map(frozenset,halves)
    else:
        cut=(len(missing)+1)//2
        a=frozenset(sorted(missing)[:cut])
        b=missing-a
    check(a|b==missing and not a&b,"reservation split")
    receipt.append([tag,r["price"],r["reserved"],len(parts),r["joins"],r["work"],
                    encode(a) or "-",encode(b) or "-"])
    return a,b


def scans(e,t,bill,check_slow=False):
    """Scores of all rooted NNIs by the four incident component messages.
    Attach an exterior including the reference to the current parent.
    For the swap of cut X to sibling S, rejoin X:S and other:exterior.
    """
    ext={t.mask:(e.fitch.leaves[0],0)}
    best=e.score(t)
    record=None
    def merge(a,b):
        z,d=e.fitch.join(a[0],b[0])
        bill["joins"]+=1
        return z,a[1]+b[1]+d
    total=0
    for p in nodes(t):
        if not p.left:
            continue
        outside=ext[p.mask]
        for c,s in ((p.left,p.right),(p.right,p.left)):
            if not c.left:
                continue
            ext[c.mask]=merge(outside,(s.profile,s.cost))
            for x,y in ((c.left,c.right),(c.right,c.left)):
                z1=merge((x.profile,x.cost),(s.profile,s.cost))
                z2=merge(outside,(y.profile,y.cost))
                _,score=merge(z1,z2)
                total+=1
                act=x.mask,s.mask
                if check_slow:
                    check(e.score(e.move(t,act))==score,"local NNI disagreement")
                if score<best or (record is not None and score==best and act<record):
                    best,record=score,act
    check(total==2*e.n-4,"missing NNI")
    bill["orientations"]+=total
    bill["scans"]+=1
    return best,record


def descend(e,node,case,index,verify,ledger,check_slow):
    bill=Counter()
    before=e.work["join"]
    while True:
        price=e.score(node)
        best,act=scans(e,node,bill,check_slow and bill["scans"]==0)
        if act:
            check(best<price,"non-strict continuation")
            node=e.move(node,act)
            check(e.score(node)==best,"mismatched improved witness")
        ledger.append([case,index,bill["scans"],price,best,*(format(x,"x") for x in act or (0,0)),
                       node.key.hex()])
        verify[best].add(proper(node))
        if not act:
            break
    return (bill["scans"],bill["orientations"],bill["joins"],e.work["join"]-before,best,
            node.key.hex(),tags(proper(node)))


def nominate(folder,items,external):
    actions=defaultdict(dict)
    for r in read(folder/"choices.tsv"):
        key=r["scope"]+"-"+r["method"]
        actions[r["case"]][key]=(int(r["a"]),int(r["b"]))
    for r in read(external):
        case=r["case"]
        check(case in items and r["method"] not in actions[case],"unknown forecast key")
        actions[case][r["method"]]=int(r["a"]),int(r["b"])
    frozen=defaultdict(dict)
    for r in read(folder/"pairs.tsv"):
        a,b=int(r["a"]),int(r["b"])
        frozen[r["case"]][a,b]=r
    for case,menu in frozen.items():
        check(set(actions[case].values())<=menu.keys(),"proposal after lock")
        for method,offer in list(actions[case].items()):
            if method not in ("rank-price","rank-new","dmd-new","dmd-price"):
                continue
            slots=menu[offer]["slots"]
            candidates=[p for p,r in menu.items() if r["slots"]==slots and
                        (not method.endswith("-new") or r["shared"]=="0")]
            if candidates:
                actions[case]["matched-"+method]=min(candidates,key=lambda p:
                    (int(menu[p]["price"]),-int(menu[p]["count"]),p))
        for goal,selector in (
              ("new-direct",lambda r:r["shared"]=="0"),
              ("new-young",lambda r:r["shared"]=="0"),
              ("new-random",lambda r:r["shared"]=="0"),
              ("fresh-only",lambda r:r["shared"]=="0" and
               any(float(items[case][int(r[x])]["usage2"])==0 for x in ("a","b")))):
            candidates=[p for p,r in menu.items() if selector(r)]
            if not candidates:
                continue
            rng=Random(case+":"+goal)
            def value(pair):
                u=menu[pair]
                rise=sum(float(items[case][i]["usage2"])-float(items[case][i]["usage0"]) for i in pair)
                key=rng.random() if goal=="new-random" else rise if goal=="new-young" else 0
                return -key,int(u["price"]),-int(u["count"]),pair
            actions[case][goal]=min(candidates,key=value)
    return actions


def seal(out,forecast):
    folder=out/"held"
    check((folder/"lock.sha256").read_text()==assignments(folder,PINS),"menu changed")
    items=defaultdict(dict)
    for r in read(folder/"nodes.tsv"):
        items[r["case"]][int(r["id"])]=r
    offers=nominate(folder,items,forecast)
    path=folder/"actions.tsv"
    table(path,"case method a b",[[c,k,*v] for c,d in offers.items()for k,v in d.items()])
    (folder/"policy.txt").write_text(digest(Path(__file__))+"\n"+digest(forecast)+"\n")
    (folder/"actions.sha256").write_text(assignments(folder,("policy.txt","actions.tsv","lock.sha256")))


def argmax(tool,dir,tag,e,jobs):
    keys={}
    for menu in jobs.values():
        keys.setdefault(menu,len(keys))
    receipts=batch(tool,dir/"native",tag,[(e,m,frozenset(),0) for m in keys])
    lookup={}
    for m,(r,tree,held) in zip(keys,receipts,strict=True):
        check(tree and not held,"trace cap")
        v,n,check_work=price(e,m)
        check(int(r["price"])==v,"native price mismatch")
        t=e.read(frozenset(k for k,_ in tree if k!=e.full))
        check(literal_tree(t)==tree and e.score(t)==v,"witness integrity")
        lookup[m]=(t,v,n,int(r["joins"]),int(r["work"]),check_work)
    return {k:lookup[m] for k,m in jobs.items()}


def evaluate(tool,root,out,publish):
    folder=out/"held"
    check((folder/"lock.sha256").read_text()==assignments(folder,PINS) and
          (folder/"actions.sha256").read_text()==assignments(folder,("policy.txt","actions.tsv","lock.sha256"))
          and (folder/"policy.txt").read_text().splitlines()[0]==digest(Path(__file__)),"policy drift")
    arms=defaultdict(dict)
    for r in read(folder/"actions.tsv"):
        arms[r["case"]][r["method"]]=int(r["a"]),int(r["b"])
    items=defaultdict(dict)
    for r in read(folder/"nodes.tsv"):
        items[r["case"]][int(r["id"])]=decode(r["rules"])
    proof={(r["case"],int(r["a"]),int(r["b"])):r for r in read(folder/"labels.tsv")}
    traces,finals,reserved,runs,witnesses=[],[],[],[],[]
    for panel in SETS:
        e=Alignment(root,panel)
        source=records(e,out,panel,True)
        verify=defaultdict(set)
        for group in range(4):
            case=f"{panel}-{group}"
            prefix=[source(group,t) for t in (-4,-2,0)]
            base=merged(prefix[-1][:3])
            budgets={"reservation":reservations(tool,e,out,case,prefix,reserved)}
            for name,(i,j) in arms[case].items():
                budgets[name]=(items[case][i],items[case][j])
            stream1,stream2=source(group,4),source(group,8)
            jobs,choices,slots={},{},{}
            for name,(x,y) in budgets.items():
                check(not x&y and len(x|y)<=16 and not (x|y)&base,"unregistered action")
                for arm,stored in zip(ALL,(frozenset(),x,y,x|y),strict=True):
                    key=(name,arm)
                    slots[key]=len(stored)
                    choices[key]=stored
                    jobs[key]=merged(stream1)|stored
            first=argmax(tool,out,case+"-4",e,jobs)
            jobs={}
            for key,stored in choices.items():
                t,p,n,*_=first[key]
                verify[p].add(proper(t))
                name,arm=key
                if name!="reservation":
                    r=proof[case,*arms[case][name]]
                    p0,n0={"base":("base","orig"),"a":("left","left_count"),
                           "b":("right","right_count"),"both":("price","count")}[arm]
                    check((p,n)==(int(r[p0]),int(r[n0])),"incremental omission contrast")
                carrier=t if p<min(map(e.score,stream1)) else min(stream1,key=lambda x:(e.score(x),x.key))
                jobs[key]=merged(carry(e,carrier,stream2))|stored
            second=argmax(tool,out,case+"-8",e,jobs)
            done={}
            for key,(t,p,n,cost,work,checks) in second.items():
                name,arm=key
                prev,v,ways,j,w,a=first[key]
                verify[p].add(proper(t))
                if t.key not in done:
                    ix=len(done)
                    done[t.key]=ix,descend(e,t,case,ix,verify,traces,ix==0 and group==0)
                    witnesses.append([case,ix,t.key.hex(),tags(proper(t)),done[t.key][1][-2],done[t.key][1][-1]])
                index,tail=done[t.key]
                runs.append([case,name,arm,slots[key],v,ways,p,n,j+cost,w+work,a+checks,index,*tail[:-2]])
                if arm=="both":
                    finals.append([case,name,slots[key],v,p,tail[-3],tail[-2]])
            print("continued",case,len(done),flush=True)
        e.verify(verify)
    table(folder/"runs.tsv","case method arm slots early first_count late second_count joins work checks id "
          "scans trials nni_joins rebuild final",runs)
    table(folder/"traces.tsv","case id step before after x y key",traces)
    table(folder/"witnesses.tsv","case id initial prior key final",witnesses)
    table(folder/"reservations.tsv","case price used components joins work a b",reserved)
    table(publish/"t20-terminal.tsv","case method slots early late final key",finals)


if __name__=="__main__":
    cli=ArgumentParser(description=__doc__)
    cli.add_argument("phase",choices=("seal","run"))
    cli.add_argument("tool",type=Path)
    cli.add_argument("root",type=Path)
    cli.add_argument("out",type=Path)
    cli.add_argument("publish",type=Path)
    cli.add_argument("--forecasts",type=Path)
    a=cli.parse_args()
    if a.phase=="seal":
        seal(a.out,a.forecasts)
    else:
        evaluate(a.tool,a.root,a.out,a.publish)
