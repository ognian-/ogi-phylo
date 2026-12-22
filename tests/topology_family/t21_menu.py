"""Before donor intervention, quote the current choices and seal physical omissions."""
from argparse import ArgumentParser
from collections import defaultdict, Counter
from itertools import product
from pathlib import Path
from random import Random

from a15_founder import Experiment, check, nni, parse, proper, table, tags
from a15_founder_native import digest, read
from t17_founder_starts import assignments
from t19_replan import Projection, merged, literal_tree
from t20_live import ALL, argmax, reservations
from t20_menu import Quotes, build, common, decode, encode
from t20_reach import supports
from t21_acquire import TOOL, literal

PINS=("opens.tsv","pair.tsv","choices.tsv","offers.tsv","spec.txt","schedule.txt")
SPEC="""Eight one-pass adaptive donations, plus a replay with the corresponding
no-purchase donation stream. Where there is a neutral and uphill physical
pair, separately scout the corresponding actual physical endpoint first,
then return to minimum witness proposals. Active grammar accumulates
every donor. Each omission has the same maximum of 16 purchased splits.
Observation checkpoints are after complete donations, at wave 8, and at
the last complete donation inside the componentwise cap of 7M TBR,
4M donor profile and 5M native chart work, including the opening chart.
Keep wave 0 when a stream terminates. A deterministic repeated source
which gains no further grammar split is a fixed point. Censor unhit
targets. Targets are one, four, eight and twelve below the opening
no-purchase price. Also measure first hit on 629 and 628.
"""


def uncode(text):
    return decode(text) if text!="-" else frozenset()


def four(e,base,a,b,q):
    check(not base&(a|b) and not a&b and len(a|b)<=16,"unbillable decision")
    x,y,z=q.apply(a),q.apply(b),q.apply(a|b)
    use=common(q.base,x,y,z)
    reach=supports(e,base,a,b)
    check(not use or reach&8,"infeasible co-use")
    return (*q.base,*x[:2],*y[:2],*z[:2],use,reach)


def neutral(e,case,active,t,q,rows):
    """Two legal physical NNIs retaining the same context in both orders.

    Signed effects refer to those trees. A grammar holding a worse NNI
    can always ignore it, so signed effects are not grammar prices.
    """
    base=e.score(t)
    old=literal_tree(t)
    singles=[[],[]]
    for move,child,parent in nni(t):
        u=e.move(t,move)
        d=e.score(u)-base
        if d not in (0,1):
            continue
        additions=literal_tree(u)-active
        if len(additions)==2:
            singles[d].append((move,child,parent,additions,u))
    links=[]
    far=[]
    for i,j in product(range(len(singles[0])),range(len(singles[1]))):
        (_,c,p,a,_),(_,d,r,b,_) = singles[0][i],singles[1][j]
        if a&b or {c,p}&{d,r}:
            continue
        close=any(n in {c,p} for _,ab in b for n in ab) or any(
                  n in {d,r} for _,ab in a for n in ab)
        (links if close else far).append((i,j))
    rng=Random("attack:"+case)
    rng.shuffle(links)
    rng.shuffle(far)
    samples=[]
    for kind,combos in (("near",links[:96]),("far",far[:96])):
        for i,j in combos:
            x,_,_,a,left=singles[0][i]
            y,_,_,b,right=singles[1][j]
            t1=e.move(left,y)
            t2=e.move(right,x)
            if t1 is None or t2 is None:
                continue
            check(t1.key==t2.key and literal_tree(t1)-old==a|b,"noncommuting donor edits")
            p=e.score(t1)
            vals=four(e,active,a,b,q)
            check(vals[-1]==15,"incomplete four-route control")
            rows.append([case,kind,i,j,base,base,base+1,p,*vals,
                         *(format(z,"x") for z in x+y)])
            key=(p,vals[6],-vals[8],-vals[7],i,j)
            samples.append((key,a,b,(t,left,right,t1),kind,i,j))
    check(samples,"missing physical alternatives")
    return min(samples,key=lambda r:r[0]),len(links),len(far)


def regular(e,tool,out,tables):
    observations={(int(r["group"]),int(r["step"]),int(r["donor"])):r
                  for r in read(out/"lineages.tsv")}
    project=Projection(e)
    for step in (2,8):
        for g in range(6):
            case=f"t{step}-{g}"
            prefix=[]
            for h in (0,step//2,step):
                layer=[]
                for i in range(4):
                    r=observations[g,h,i]
                    check(int(r["seed"])==38101+4*g+i,"different founder")
                    v=e.read(parse(r["clades"]))
                    check(e.score(v)==int(r["score"]) and v.key.hex()==r["key"],"lineage drift")
                    layer.append(v)
                # The T20 generator takes the first three as the active
                # union. Repeating the first leaves exactly two active.
                prefix.append([*layer[:2],layer[0],*layer[2:]])
            active=merged(prefix[-1][:3])
            stats=Counter()
            nodes,pairs=build(e,case,prefix,project,stats)
            tables["pairs"].extend(pairs)
            tables["nodes"].extend(nodes)
            offers={}
            best=min(pairs,key=lambda p:(p[6],-p[7],p[1],p[2]))
            rng=Random("matched:"+case)
            slot=[r for r in pairs if r[3]==best[3]]
            def synergy(p):
                return min(nodes[p[1]][16],nodes[p[2]][16])-p[6]
            for label,p in (
                ("direct",best),("matched",rng.choice(slot)),
                ("joint",min(pairs,key=lambda p:(-synergy(p),p[6],-p[8],-p[7],p[1],p[2])))):
                i,j=p[1:3]
                offers[label]=decode(nodes[i][5]),decode(nodes[j][5]),None,f"{i},{j}"
            a,b=reservations(tool,e,out,case,prefix,tables["reserve"])
            offers["reserve"]=a,b,None,"bank"
            q=Quotes(e,active)
            root=argmax(tool,out,case+"-open",e,{0:active})[0][0]
            before=e.work.copy()
            rec,near,far=neutral(e,case,active,root,q,tables["physical"])
            _,a,b,trees,kind,i,j=rec
            offers["uphill"]=a,b,trees,f"{kind},{i},{j}"
            tables["cost"].append([case,len(nodes),len(pairs),len(slot),stats["prefix"],
                 stats["joins"],stats["roots"],stats["full_checks"],near,far,
                 e.work["join"]-before["join"],q.bill["joins"],q.bill["roots"]])
            yield case,active,offers


def external(e,out,path):
    chosen=read(path/"physical.tsv")[:8]
    check(len(chosen)==8,"transfer sample")
    for r in chosen:
        case="ext-"+str(r["case"])
        trees=[]
        for k in ("old","a","b","ab"):
            u=literal(e,path/"physical"/f"{r['case']}-{k}.pb")
            check(proper(u)==parse(r[k]),"external order or labels")
            trees.append(u)
        old,left,right,both=map(literal_tree,trees)
        a,b=left-old,right-old
        check(not a&b and both-old==a|b and len(a|b)<=16 and
              list(map(e.score,trees))==[629,629,630,630],"nonlocal external intervention")
        yield case,old,{"uphill":(a,b,trees,"B21")}


def freeze(root,tool,out,path):
    check(digest(tool)==TOOL,"wrong binary")
    e=Experiment(root)
    tables=defaultdict(list)
    cases=external(e,out,path) if path else regular(e,tool,out,tables)
    validate=defaultdict(set)
    for case,base,offers in cases:
        q=Quotes(e,base)
        tables["opens"].append([case,encode(base),*q.base])
        for method,(a,b,trees,source) in offers.items():
            facts=four(e,base,a,b,q)
            tables["choices"].append([case,method,source,len(a),len(b),*facts])
            tables["offers"].append([case,method,encode(a)or"-",encode(b)or"-"])
            if trees:
                for arm,t in zip(ALL,trees,strict=True):
                    validate[e.score(t)].add(proper(t))
                    tables["pair"].append([case,arm,e.score(t),t.key.hex(),tags(proper(t))])
        print("quoted",case,flush=True)
    e.verify(validate)
    fields="base count0 left countA right countB price count joint reach"
    for label,header in (
        ("opens","case rules base count"),
        ("pair","case arm price key clades"),
        ("offers","case method a b"),
        ("choices","case method source slotsA slotsB "+fields),
        ("physical","case kind i j old a b ab "+fields+" cutA graftA cutB graftB"),
        ("nodes","case id n slots anchor rules active0 active1 active2 usage0 usage1 usage2 "
                 "reach0 reach1 reach2 slack price count joins"),
        ("pairs","case a b slots base orig price count shared joins"),
        ("reserve","case price used components joins work a b"),
        ("cost","case nodes pairs same_slots prefix joins roots audit near far nni quote roots2")):
        if label in tables:
            table(out/(label+".tsv"),header,tables[label])
    (out/"spec.txt").write_text(digest(Path(__file__))+"\n"+digest(tool)+"\n")
    (out/"schedule.txt").write_text(SPEC)
    (out/"lock.sha256").write_text(assignments(out,PINS))


if __name__=="__main__":
    cli=ArgumentParser(description=__doc__)
    for x in ("root","tool","out"):
        cli.add_argument(x,type=Path)
    cli.add_argument("--external",type=Path)
    a=cli.parse_args()
    a.out.mkdir(parents=True,exist_ok=True)
    check(not (a.out/"lock.sha256").exists(),"menu already frozen")
    freeze(a.root,a.tool,a.out,a.external)
