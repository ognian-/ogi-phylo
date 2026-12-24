"""Audit U34. Reapply all prefixes, then certify unrooted traces and physical grafts."""
from argparse import ArgumentParser
from collections import Counter
from pathlib import Path

from campaign import table
from optimal import check
from u29_region import encode, nodes, productions, volume

from u30_run import rows

from u31_check import collect, ints
from u31_windows import Local
from u32_center import orient
from u32_inputs import boundary
from u32_support import signature, support
from u34_inputs import A33, GROUPS, donors, windows, fresh, regression
from u33_check import run_check, graft
from u34_walk import CHARGES, SCALAR, selected, policies
from hashlib import sha256
from itertools import product
from u29_region import pair

RESULT = "group region panel n fresh score lower optimum count closed recovered sha256"


def names(r,lines,best,count,known):
    # Enumerate each physical optimum. Keep only the encoded names, never
    # the complete set of nested trees for the multi-million-name donor.
    ua = r.all+1
    edges = {}
    for j,m,n,rule in lines:
        if rule=="-":
            edges[j] = [(m,)]
        elif j<len(lines):
            edges[j] = [pair(a,b) for k in rule.split(",")
                        for a,b in product(*(edges[int(i)] for i in k.split("/")))]
        else:
            top = rule.split(",")
    price = known.get("graft")
    observed,clades,rules = set(),Counter(),Counter()
    for k in top:
        for a,b in product(*(edges[int(i)] for i in k.split("/"))):
            tree = orient(pair(a,b),ua)
            check(r.price(tree)==best and (price is None or price(tree)==best),"bad physical price")
            observed.add(encode(tree))
            clades.update(v[0] for v in nodes(tree))
            rules.update((x,y) for _,x,y in productions(tree))
    check(len(observed)==count,"multiplicity or orientation")
    digest = sha256()
    for name in sorted(observed):
        digest.update((name+"\n").encode())
    check(known.setdefault("sha256",digest.hexdigest())==digest.hexdigest(),"different names")
    known["freq"] = clades,rules
    known["names"] = observed


def certify(r,folder,best,count,known,arms,factor):
    book = rows(folder/"runs.tsv")
    check(tuple(z["arm"] for z in book)==arms and all(z["region"]==r.name for z in book),"arm rotation")
    stages,clock,scans,graph = [collect(folder/(k+".tsv"),lambda z:z["arm"])
                                for k in ("ledger","clocks","scans","dag")]
    check(stages.keys()==clock.keys()==set(arms) and scans.keys()<=set(arms)
          and graph.keys()<=set(arms) and all(z["region"]==r.name
          for log in (stages,clock,scans,graph) for lines in log.values() for z in lines),"arm history")
    done = 0
    prefixes = {}
    stats = {z["arm"]:z for z in rows(folder/"native.tsv")}
    check(tuple(stats)==arms,"native coverage")
    for line in book:
        arm = line["arm"]
        steps = clock[arm]
        z = stats[arm]
        route = selected(r,int(stages[arm][0]["score"])) if arm=="SELECT" else arm
        prefix,method = route.split("-")
        path = [tuple(v.values())[2:] for v in stages[arm][:-1]]
        check(prefixes.setdefault(prefix,path)==path and route==z["route"] and
              ints(z,CHARGES)==ints(line,CHARGES) and min(ints(z,SCALAR))>=0 and
              all(0<=int(z["compile_"+k])<=int(z["fill_"+k])<=int(z["trace_"+k])
                  for k in ("cpu","wall")),"native charge")
        if method=="plain":
            check(not any(ints(z,SCALAR)[3:]),"unused conflict charge")
        if arm=="SELECT":
            target = next(x for x in book if x["arm"]==route)
            check(tuple(line.values())[2:]==tuple(target.values())[2:]
                  and ints(z,SCALAR)==ints(stats[route],SCALAR),"selector drift")
        if line["status"]=="complete":
            end = steps.pop()
            check(end["step"]=="support" and all(int(end[k])>=int(steps[-1][k])
                  for k in ("cpu_ns","wall_ns")),"frequency clock")
        run_check(r,prefix,line,stages[arm],steps,scans[arm],graph[arm],
                  best,count,factor)
        if line["status"]!="complete":
            continue
        done += 1
        lines = tuple((*ints(row,"node mask count"),row["edges"]) for row in graph[arm])
        heads = line["roots"]
        ua = r.all+1
        clade,rule = support(lines,heads,ua)
        check(line["signature"]==signature(clade,rule) and ints(line,"visits clades whole")==
              (len(lines)+int(line["rules"])+r.size,len(clade),len(rule)),"support bill")
        if (lines,heads) not in known["graphs"]:
            names(r,lines,best,count,known)
            known["graphs"].add((lines,heads))
        check((clade,rule)==known["freq"] and stages[arm][-1]["champion"] in known["names"]
              and ints(z,"price count")== (best-r.offset,count),"physical frequency or witness")
    return done


def verify(root,run,dest,group):
    f = run/group
    grants,tests = [],[]
    live = {"real":windows(root),"donor":donors(root,grants),
            "random":fresh(),"regression":regression(root)}[group]
    cover = {(v["region"]):v for v in rows(root/A33/"unified/u33-cover.tsv")}
    reopen = {(v["region"],v["arm"]):v for v in rows(run/("retry-"+group+".tsv"))}
    key = None
    for j,(raw,truth,original) in enumerate(zip(rows(f/"inputs.tsv"),rows(f/"oracle.tsv"),live,strict=True)):
        r = Local(raw)
        best,count = ints(truth,"optimum count")
        check(truth["region"]==r.name and int(truth["total"])==volume((r.all,))==int(raw["total"]) and
              ints(raw,"score lower quota")== (r.score,r.lower,r.quota) and
              r.lower<=best<=int(truth["cap"])<=r.score and 0<count<=int(truth["tested"]),"oracle")
        physical = group in ("real","donor")
        check(tuple(map(str,boundary(original) if physical else original))==tuple(raw.values()),"changed input")
        ident = (r.name.removesuffix("-shuffled"),r.above,tuple(r.tips.values()),r.offset,best,count)
        if ident!=key:
            known = {"graphs":set()}
            key = ident
        folder = f/r.name
        if physical and not j%2:
            known["graft"] = graft(original)
        done = certify(r,folder,best,count,known,policies(r,j),216)
        failed = tuple(x["arm"] for x in rows(folder/"runs.tsv") if x["status"]=="refused")
        if failed:
            sub = run/"recovery"/group/r.name
            check(certify(r,sub,best,count,known,failed,4096)==len(failed),"no recovery")
            for z in rows(sub/"runs.tsv"):
                x = reopen.pop((r.name,z["arm"]))
                check(int(x["reopening"])==int(z["total"])>216*r.quota
                      and int(x["tightened"])==int(x["prefix"])+sum(int(x["tight_"+k])
                      for k in CHARGES.split()) and int(x["fits"])==(int(x["tightened"])<=216*r.quota)
                      and ints(x,"optimum count")== (best,count),"wrong diagnostics")
        if group=="regression":
            ref = cover[r.name if r.name in cover else r.name+"-full"]
            sub = run/"recovery"/group/r.name if r.name.startswith("hold-") and "PR-cover" in failed else folder
            q, = [v for v in rows(sub/"runs.tsv") if v["arm"]=="PR-cover"]
            v, = [v for v in rows(sub/"native.tsv") if v["arm"]=="PR-cover"]
            check(ints(ref,"optimum count spent masks credits pair_hits triple_hits")==
                  (best,count,int(q["total"]),*ints(v,"lookups credits pairs triples"))
                  and ref["names"] in ("-",known["sha256"]),"U33 conflict regression")
        if physical and j%2:
            check(tests[-1][-1]==known["sha256"] and r.name==tests[-1][1]+"-shuffled","paired mismatch")
        tests.append((group,r.name,r.panel,r.size,int(original.fresh) if physical else "-",
                      r.score,r.lower,best,count,done,len(failed),known["sha256"]))
        print(group,r.name,count,done,flush=True)
    check(not reopen,"unknown recoveries")
    if group=="donor":
        check(len(grants)==12 and [tuple(map(str,x)) for x in grants]==
              [tuple(r.values()) for r in rows(run/"u34-conditions.tsv")],"changed grant")
    table(dest/("verified-"+group+".tsv"),RESULT,tests)


if __name__=="__main__":
    p = ArgumentParser(description=__doc__)
    for name in ("root","run","dest"):
        p.add_argument(name,type=Path)
    p.add_argument("groups",nargs="*")
    a = p.parse_args()
    for group in a.groups or GROUPS:
        verify(a.root,a.run,a.dest,group)
