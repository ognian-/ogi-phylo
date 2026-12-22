"""Spend released slots against the original bank and continue to a fixed point."""
from argparse import ArgumentParser
from collections import defaultdict
from concurrent.futures import ProcessPoolExecutor
from dataclasses import dataclass
from pathlib import Path
from subprocess import run

from a15_founder import Experiment,check,parse,proper,table,tags
from a15_founder_native import digest,read
from t18_policy import price
from t19_native import batch
from t19_replan import literal_tree,merged
from t20_live import argmax
from t20_menu import decode,encode
from t21_live import get_donor
from t21_menu import uncode

OLD="larch3-A21-B21.zMYXFzug"
SEATS=16
LIMIT=100
ZERO=frozenset()
METHODS=("base","fixed","adaptive","recycle","fixed-recycle","locked","eager","volume","switch")
RUNS=("case method wave source donor physical fresh release slots bought quoted quote_work "
      "before count0 strict before_extra extra price count key rules pending profile tbr "
      "chart quotes checks done")
TOKEN=("case method wave released bought neutral")
METERS=("profile","tbr","chart","quotes")
PROLOGUE="case bank active available initial base count stored"
CASES=tuple(f"t{n}-{g}" for g in range(6) for n in (2,8))


@dataclass
class State:
    free:frozenset
    pending:frozenset=ZERO
    bought:int=0
    profile:int=0
    tbr:int=0
    chart:int=0
    quotes:int=0
    checks:int=0
    tree:object=None
    stop:bool=False


def history(e,data,case):
    n,g=case.split("-")
    n=int(n[1:])
    frames=defaultdict(list)
    for r in read(data/"lineages.tsv"):
        h=int(r["step"])
        if r["group"]==g and h in (0,n//2,n):
            v=e.read(parse(r["clades"]))
            check(e.score(v)==int(r["score"]) and v.key.hex()==r["key"],"lineage drift")
            check(len(frames[h])==int(r["donor"]),"bad prefix order")
            frames[h].append(v)
    check(len(frames)==3 and all(len(f)==4 for f in frames.values()),"missing prefix")
    bank=frozenset.union(*(merged(f)for f in frames.values()))
    first=merged(frames[n][:2])
    expected=next(r for r in read(data/"opens.tsv")if r["case"]==case)
    check(first==decode(expected["rules"]),"different opening")
    record=next(r for r in read(data/"offers.tsv")if r["case"]==case and r["method"]=="reserve")
    rights=uncode(record["a"])|uncode(record["b"])
    # The neutral control sees only frozen T21 singleton observations.
    proposals=[]
    for r in read(data/"nodes.tsv"):
        if r["case"]==case and int(r["price"])==int(expected["base"]) and int(r["count"])>int(expected["count"]):
            packet=decode(r["rules"])
            check(packet<=bank-first,"foreign packet")
            proposals.append((-int(r["count"]),len(packet),int(r["id"]),packet))
    old={}
    for r in read(data/"runs.tsv"):
        if r["case"]==case and r["method"]=="reserve":
            if r["arm"]=="base" and r["mode"]=="adaptive":
                old["base",int(r["step"])]=r
            if r["arm"]=="both" and r["mode"] in ("adaptive","fixed"):
                old[r["mode"],int(r["step"])]=r
    return first,bank,rights,[t[-1] for t in sorted(proposals)],old


def reserve(tool,e,out,tag,bids):
    unique={}
    for p in bids.values():
        unique.setdefault(p,len(unique))
    if not unique:
        return {}
    raw=batch(tool,out/"native","ask-"+tag,[(e,*k)for k in unique])
    lookup={}
    for b,(r,tree,missing) in zip(unique,raw,strict=True):
        check(tree and missing<=b[1] and len(missing)<=b[2],"failed bank trace")
        lookup[b]=(missing,int(r["price"]),int(r["work"]))
    return {k:lookup[v]for k,v in bids.items()}


def run_case(args):
    root,prev,work,case=args
    tool=prev/"integration/larch3"
    out=work/case
    out.mkdir(exist_ok=True)
    e=Experiment(root)
    base,bank,original,neutral,old=history(e,prev/"temporal",case)
    v,n,_=price(e,base)
    table(out/"opening.tsv",PROLOGUE,[[case,len(bank),len(base),len(bank-base),len(original),v,n,
                                     encode(original)or"-"]])
    chart_cache={}
    memo={}
    obs=defaultdict(set)
    runs,events,donors,witnesses=[],[],[],{}
    states={m:State(base)for m in METHODS}
    for wave in range(LIMIT):
        if all(s.stop for s in states.values()):
            break
        # The fixed streams use exactly the no-purchase proposal. The
        # switch arm changes source only after that stream has ended.
        source0=states["base"].tree
        base_over=states["base"].stop
        notes,bids,settled={},{},{}
        fixed={}
        for m,s in states.items():
            if s.stop:
                continue
            fixed[m]=m in ("fixed","fixed-recycle") or (m=="switch" and not base_over)
            check(not (fixed[m] and base_over),"fixed stream too long")
            source=source0 if fixed[m] else s.tree
            if not wave:
                released=ZERO
                fresh=0
                info=["-","-",0]
            else:
                u,profile,tbr=get_donor(e,tool,source,out,memo,donors)
                obs[e.score(u)].add(proper(u))
                s.profile+=profile
                s.tbr+=tbr
                rights=literal_tree(u)
                released=rights&s.pending
                fresh=len(rights-s.free)
                s.free|=rights
                s.pending-=released
                info=[source.key.hex(),u.key.hex(),e.score(u)]
            active=s.free|s.pending
            room=SEATS-(s.bought if m=="locked" else len(s.pending))
            trigger=(not wave and m!="base") or (wave and (
                     (m in ("recycle","fixed-recycle","locked","volume") and released) or
                     (m=="eager" and fresh)))
            if room and trigger and bank-active:
                bids[m]=(active,bank-active,room)
            notes[m]=(info,fresh,released,room,active)
        ask=reserve(tool,e,out,str(wave),bids)
        jobs={}
        for m,(info,fresh,released,room,active) in notes.items():
            s=states[m]
            if active not in settled:
                settled[active]=price(e,active)
            p0,n0,checks=settled[active]
            s.checks+=checks
            bought,p1,bill=ask.get(m,(ZERO,p0,0))
            check((p1<p0)==bool(bought) and p1<=p0,"suspicious native quote")
            if not wave and m!="base":
                check(bought==original,"opening receipt drift")
            extra=ZERO
            if m=="volume" and released and room>len(bought):
                # Spend the same newly available slots without future
                # labels. The original, individually neutral packet may
                # have lost its value by the time the slot clears.
                for bundle in neutral:
                    candidate=bundle-active-bought
                    if 0<len(candidate)<=room-len(bought):
                        extra=candidate
                        break
            check(not bought&extra and (bought|extra)<=bank-active,"foreign rights")
            s.pending|=bought|extra
            s.bought+=len(bought|extra)
            s.quotes+=bill
            check(len(s.pending)<=SEATS and not s.pending&s.free and
                  (m!="locked" or s.bought<=SEATS),"capacity exceeded")
            jobs[m]=s.free|s.pending
            notes[m]=(info,fresh,released,room,p0,n0,bought,extra,p1,bill)
        tasks={k:z for k,z in jobs.items() if z not in chart_cache}
        if tasks:
            result=argmax(tool,out,"chart-"+str(wave),e,tasks)
            for m,ans in result.items():
                chart_cache[tasks[m]]=ans
        for m,menu in jobs.items():
            s=states[m]
            u,p,n,_,cost,a=chart_cache[menu]
            info,fresh,released,room,p0,n0,bought,extra,p1,bill=notes[m]
            check(p==p1,"quote and realized price disagree")
            if wave:
                check(p<=e.score(s.tree) and p<=info[2],"worsening donation")
            if (m,wave) in old:
                r=old[m,wave]
                check((p,n,u.key.hex())==(int(r["price"]),int(r["count"]),r["key"]),
                      "T21 prefix disagreement")
            s.tree=u
            s.chart+=cost
            s.checks+=a
            obs[p].add(proper(u))
            if u.key not in witnesses:
                witnesses[u.key]=[u.key.hex(),p,tags(proper(u))]
            if fixed[m]:
                s.stop=m!="switch" and states["base"].stop
            else:
                s.stop=bool(wave and not fresh and not bought and not extra)
            runs.append([case,m,wave,*info,fresh,len(released),room,len(bought),int(m in ask),bill,
                        p0,n0,p0-p1,p1,len(extra),p,n,u.key.hex(),len(menu),len(s.pending),
                        s.profile,s.tbr,s.chart,s.quotes,s.checks,int(s.stop)])
            events.append([case,m,wave,*(encode(b)or"-" for b in (released,bought,extra))])
    check(all(s.stop for s in states.values()),"not converged")
    e.verify(obs)
    table(out/"runs.tsv",RUNS,runs)
    table(out/"events.tsv",TOKEN,events)
    table(out/"donors.tsv","source price key after profile tbr start_pb witness_pb clades",donors)
    table(out/"witnesses.tsv","key price clades",witnesses.values())
    print(case,"fixed point",wave,len(donors),len(chart_cache),flush=True)


def execute(root,out,workers):
    check(1<=workers<=2,"worker limit")
    prev=root/OLD
    here=Path(__file__).parent
    run(["sha256sum","--quiet","-c",here/"t22_pins.sha256"],cwd=prev,check=True)
    out.mkdir(exist_ok=True)
    lock="".join(digest(here/x)+"  "+x+"\n"for x in
                 ("t22_pins.sha256","t22_protocol.txt","t22_live.py"))
    path=out/"acquisition.sha256"
    check(not path.exists() or path.read_text()==lock,"protocol drift")
    path.write_text(lock)
    with ProcessPoolExecutor(max_workers=workers) as pool:
        list(pool.map(run_case,((root,prev,out,c)for c in CASES)))


if __name__=="__main__":
    cli=ArgumentParser(description=__doc__)
    cli.add_argument("root",type=Path)
    cli.add_argument("out",type=Path)
    cli.add_argument("--workers",type=int,default=2)
    a=cli.parse_args()
    execute(a.root.resolve(),a.out.resolve(),a.workers)
