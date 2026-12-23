"""Retrospective T26 d10 test of cut loss before normalized usage changes."""
from argparse import ArgumentParser
from collections import Counter
from dataclasses import dataclass
from pathlib import Path
from tempfile import TemporaryDirectory

from a15_founder import check,table
from a15_founder_native import read
from b26_block_freeze import FILES,opening
from t18_policy import viable
from t19_replan import literal_tree
from t21_menu import uncode
from t25_factor import norm,project,tagged,text,exhaustive
from t25_response_acquire import Physical,writepins
from t25_response_scale import blocks,chart
from t26_live import timeline

DETAIL="group packet step price count usage cuts boundary mandatory lost dependent bypass local_lost local_dependent local_bypass changed drift"
NAMES="group packet step cuts boundary mandatory dependent_loss bypass_loss"
SUMMARY="cohort window scope event receivers groups losses changes both loss_only change_only neither losses_groups changes_groups both_groups"
OUTPUT="t26-factor-lead"


def required(full,arcs):
    """Intersection of the internal clades in all winning named trees."""
    bits={m:1<<i for i,m in enumerate(sorted({r[0]for r in arcs}))}
    must={}
    for m,z,a,x,b,y in sorted(arcs):
        seen=bits[m]
        for c,p in ((a,x),(b,y)):
            if c.bit_count()>1:
                seen|=must[c,p]
        must[m,z]=must.get((m,z),seen)&seen
    all_bits=(1<<len(bits))-1
    for (m,z),b in must.items():
        if m==full:
            all_bits&=b
    return {m for m,x in bits.items()if x&all_bits}


@dataclass
class State:
    usage: Counter
    cuts: set
    boundary: set
    mandatory: set


def assess(e,menu,packet,reference):
    t=chart(e,viable(e,menu))
    cuts=set(t.mass)
    mandatory=required(e.full,t.arcs)
    check(e.full in cuts and cuts<=mandatory,"nonmandatory cut")
    parents={m:min(c for c in cuts if m!=c and m&c==m)for m in cuts if m!=e.full}
    size,_=blocks(e,t,cuts,parents)
    check((t.price,t.count,sum(n>1 for n in size.values()))==
          tuple(int(reference[x])for x in ("price","count","factors")),"B26 disagreement")
    tags={r:1<<i for i,r in enumerate(sorted(packet))}
    owner={r:min(c for c in cuts if c&r[0]==r[0])for r in packet}
    local,h=project(e,t,cuts,parents,tags,owner)
    check(h==tagged(e.full,t.arcs,{},tags),"product histogram disagrees with uncut grammar")
    boundary=set(local)|{m for m,p in parents.items()if p in local}
    return State(h,cuts-{e.full},boundary-{e.full},mandatory-{e.full})


def changes(before,after):
    # All signal definitions depend on this transition alone.
    lost=before.cuts-after.cuts
    return {scope:{"lost":lost&subset,"dependent":lost&subset&after.mandatory,
                   "bypass":(lost&subset)-after.mandatory}
            for scope,subset in (("all",before.cuts),("local",before.boundary))}


def control():
    """A surviving clade can lose independence without being bypassed."""
    from types import SimpleNamespace
    from a13_response_junction import Fitch
    from t18_small import families,cost
    cols=[(0,0,0,1,1,1)]
    f=Fitch([[1<<v for v in c]for c in cols])
    e=SimpleNamespace(full=31,fitch=f,tips={m:SimpleNamespace(profile=p)
                                         for m,p in f.leaves.items()if m})
    first={(31,(15,16)),(7,(3,4)),(15,(7,8)),(3,(1,2))}
    extra={(7,(2,5)),(31,(7,24)),(5,(1,4)),(24,(8,16))}
    bypass={(28,(12,16)),(31,(3,28)),(12,(4,8)),(3,(1,2))}
    cases=[]
    for menu in (first,first|extra,first|bypass):
        labels={t:cost(t,cols)for t in families(31)if t<=menu}
        best=min(labels.values())
        winners=[t for t,v in labels.items()if v==best]
        t=chart(e,menu)
        necessary=set.intersection(*({m for m,x in w}for w in winners))
        check((t.price,t.count,required(e.full,t.arcs))==(best,len(winners),necessary),
              "literal mandatory clades")
        cuts=set()
        for m in necessary:
            left=[frozenset(r for r in w if r[0]&m==r[0])for w in winners]
            right={w-u for w,u in zip(winners,left,strict=True)}
            if len(set(left))*len(right)==len(winners):
                cuts.add(m)
        check(set(t.mass)==cuts,"literal product cuts")
        cases.append(State(Counter(),cuts,{7}&cuts,necessary))
    for i,reason in enumerate(("dependent","bypass"),1):
        check(changes(cases[0],cases[i])["local"][reason]=={7},"wrong loss mechanism")


def codes(ms):
    return ",".join(format(m,"x")for m in sorted(ms))or"-"


def collect(root,campaign):
    e=Physical(root,"d10")
    frozen=campaign/"packets/frozen"
    check(writepins(frozen,FILES)==(frozen/"freeze.sha256").read_text(),"B26 freeze drift")
    heads={(int(r["group"]),int(r["packet"])):r for r in read(frozen/"receivers.tsv")}
    refs={(int(r["group"]),int(r["packet"]),int(r["step"])):r
          for r in read(campaign/"packets/menus.tsv")
          if r["panel"] in ("selected","other")and r["step"] in ("0","1","2")}
    check(len(heads)==78 and len(refs)==234,"incomplete panel")
    detail,names,receivers=[],[],[]
    for g in range(10):
        base,choices=opening(e,campaign/"temporal",g)
        path=timeline(e,campaign/"temporal",g)[:3]
        check([r["wave"]for r in path]==[1,2,3],"missing donors")
        for j,p in enumerate(choices):
            head=heads.pop((g,j))
            check(len(p)==4 and p==uncode(head["rights"]),"wrong packet identity")
            menu=base|p
            events=[]
            for h,row in enumerate(path):
                if h:
                    menu|=literal_tree(row["donor"])
                check(menu==row["free"]|(path[0]["held"]-choices[0])|p,"incorrect receiver")
                ref=refs.pop((g,j,h))
                check(ref["panel"]==("selected"if j==0 else "other"),"wrong cohort")
                now=assess(e,menu,p,ref)
                if h==0:
                    last=start=now
                    check((head["price"],head["count"])==(ref["price"],ref["count"]),"opening mismatch")
                change=not norm(last.usage,now.usage)
                drift=not norm(start.usage,now.usage)
                delta=changes(last,now)
                if h:
                    events.append((delta,change))
                detail.append([g,j,h,ref["price"],ref["count"],text(now.usage),len(now.cuts),
                              len(now.boundary),len(now.mandatory),
                              *(len(v)for scope in delta.values()for v in scope.values()),
                              int(change),int(drift)])
                names.append([g,j,h,*(codes(s)for s in (now.cuts,now.boundary,now.mandatory,
                                  delta["all"]["dependent"],delta["all"]["bypass"]))])
                last=now
            receivers.append((g,j,*events,drift))
        print("checked",g,len(choices),flush=True)
    check(not heads and not refs,"unused reference")
    return detail,names,receivers


def summary(receivers):
    for cohort in ("all","selected","other"):
        subset=[r for r in receivers if cohort=="all" or (cohort=="selected")== (r[1]==0)]
        for window in ("same1","same2","lead","first","cumulative"):
            # First restricts lead to receivers unchanged through +1.
            sample=[r for r in subset if window!="first" or not r[2][1]]
            for scope in ("all","local"):
                for event in ("lost","dependent","bypass"):
                    signal,change=[],[]
                    for g,j,a,b,drift in sample:
                        signal.append(bool((b if window=="same2"else a)[0][scope][event]))
                        change.append(drift if window=="cumulative"else
                                      (a if window=="same1"else b)[1])
                    both=[x and y for x,y in zip(signal,change,strict=True)]
                    n,k,q,z=len(sample),sum(signal),sum(change),sum(both)
                    groups=[len({row[0]for row,s in zip(sample,v,strict=True)if s})
                            for v in ([True]*n,signal,change,both)]
                    yield [cohort,window,scope,event,n,groups[0],k,q,z,k-z,q-z,n-k-q+z,*groups[1:]]


def run(root,campaign,report,verify):
    exhaustive()
    control()
    detail,names,receivers=collect(root,campaign)
    derived=campaign/"factor-lead"
    if not verify:
        for folder in (derived,report):
            folder.mkdir(parents=True,exist_ok=True)
    with TemporaryDirectory()as tmp:
        for name,header,rows in ((OUTPUT+".tsv",SUMMARY,summary(receivers)),
                                 (OUTPUT+"-states.tsv",DETAIL,detail),("named-cuts.tsv",NAMES,names)):
            f=Path(tmp)/name
            table(f,header,rows)
            for path in ([derived/f.name]if name=="named-cuts.tsv"else [derived/f.name,report/f.name]):
                if not verify:
                    path.write_bytes(f.read_bytes())
                check(path.read_bytes()==f.read_bytes(),"table drift "+str(path))


if __name__=="__main__":
    cli=ArgumentParser(description=__doc__)
    cli.add_argument("root",type=Path)
    cli.add_argument("campaign",type=Path)
    cli.add_argument("report",type=Path)
    cli.add_argument("--check",action="store_true")
    args=cli.parse_args()
    run(args.root,args.campaign,args.report,args.check)
