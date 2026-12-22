"""Independently replay active rights, physical witnesses and score-volume tradeoffs."""
from argparse import ArgumentParser
from collections import Counter, defaultdict
from pathlib import Path
from statistics import median

from a15_founder import check, parse, table
from a15_founder_native import read, digest
from t17_founder_starts import assignments
from t17_outcomes import restricted_count
from t17_retention import solve
from t18_policy import decode, price, viable
from t18_walk import Alignment
from t19_founders import FILES
from t19_replan import MODES, K, carry, frames, merged, digest_rules, literal_tree
from t19_streams import PANELS, PILOTS

ALL = PILOTS+PANELS


def verify_group(e, out, panel, group, steps, history, intersections, checks):
    stream = dict(frames(e,out,panel,group))
    verify = defaultdict(set)
    visits = 0
    final = {}
    for mode in MODES:
        retained = frozenset()
        prior = None
        for t in (0,4,8,12):
            key = (group,t,mode)
            a,b = history[key],steps[key]
            current = carry(e,prior,stream[t][:3])
            active = merged(current)
            check(digest_rules(e,active)==a["active"],"stale grammar")
            payload = bytes.fromhex(a["payload"]) if a["payload"]!="-" else b""
            selected = decode(e,payload)
            if t==12:
                check(retained==selected,"last payload changed")
            else:
                offered = retained | frozenset.union(*(merged(stream[j] if not t else
                    carry(e,prior,stream[j][:3])) for j in (t-4,t-2,t)))
                check(selected<=offered-active and
                      len(selected)==(0 if mode=="none" else min(K,len(offered-active))),"future borrowing")
            retained = selected
            menu = active|selected
            x,y,charge = price(e,menu)
            visits += charge
            witness = e.read(parse(a["clades"]))
            check((x,y)==(int(b["price"]),int(b["count"])) and e.score(witness)==x and
                  witness.key.hex()==a["witness"] and literal_tree(witness)<=menu and
                  len(payload)==int(b["bytes"]) and len(payload)<=K*2*((e.n+7)//8),"wrong score or rights")
            verify[x].add(parse(a["clades"]))
            if t==12:
                final[mode]=(solve(e,viable(e,menu)), menu)
                continue
            prior = min(current,key=lambda q:(e.score(q),q.key))
            strict = x<e.score(prior)
            check(strict==bool(int(b["accepted"])),"false adoption")
            if strict:
                prior=witness
            future = merged(carry(e,prior,stream[t+4][:3]))
            score,count,charge = price(e,future|selected)
            visits += charge
            check((score,count)==(int(b["next"]),int(b["next_count"])),"future price")
    e.verify(verify)
    checks.append([panel,group,visits,sum(map(len,verify.values()))])
    for key in ("none","direct","reserve_direct"):
        ref, menu = final[key]
        for mode,(p,other) in final.items():
            shared = 0
            if p.price==ref.price:
                shared=restricted_count(ref,other)
                check(shared==restricted_count(p,menu),"asymmetric family count")
            intersections.append([panel,group,key,mode,ref.price,p.price,ref.count,p.count,shared,
                                  p.count-shared,ref.count-shared])


def collect(groups, field):
    return sum(int(x[field]) for x in groups)


def summarize(publish, data, comparisons, checks, uptake):
    metrics = "accepted gain reserve_gain inside offers products native replay checks total work replay_work searches follow"
    table(publish/"t19-overlap.tsv",
          "panel group reference mode base price original count shared gained lost",comparisons)
    table(publish/"t19-checks.tsv","panel group joins verified",checks)
    table(publish/"t19-dynamics.tsv",
          "panel mode stored legal enabled active used compulsory disappeared returned",uptake)
    table(publish/"t19-steps.tsv"," ".join(data[0]),[list(r.values()) for r in data])
    summary=[]
    paired=[]
    for panel in ALL+("founders","controls","all"):
        pool = PILOTS if panel=="founders" else PANELS if panel=="controls" else ALL if panel=="all" else (panel,)
        for mode in MODES:
            observations = [r for r in data if r["mode"]==mode and r["panel"] in pool]
            head = [r for r in observations if r["step"]=="0"]
            tail = [r for r in observations if r["step"]=="12"]
            time = {}
            for r in observations:
                if int(r["accepted"]):
                    time.setdefault((r["panel"],r["group"]),int(r["step"]))
            summary.append([panel,mode,len(head),collect(head,"input"),collect(tail,"price"),
                            len(time),median(time.values()) if time else "-",
                            *(collect(observations,k) for k in metrics.split()),
                            max(int(r["bytes"]) for r in observations),max(int(r["total"]) for r in observations)])
            for ref in ("none","direct","reserve_direct"):
                rows = [r for r in comparisons if r[0] in pool and r[2]==ref and r[3]==mode]
                score = [r[4]-r[5] for r in rows]
                equal = [r for r in rows if r[4]==r[5]]
                counts = [r[7]-r[6] for r in equal]
                paired.append([panel,mode,ref,len(rows),sum(score),sum(x>0 for x in score),
                               len(equal),sum(x<0 for x in score),sum(x>0 for x in counts),counts.count(0),
                               sum(x<0 for x in counts),sum(r[9]>0 for r in equal),
                               round(median(r[7]/r[6] for r in equal),7) if equal else "-"])
    table(publish/"t19-summary.tsv","panel mode groups input output adopters first_median "+metrics+
          " peak_payload peak_joins",summary)
    table(publish/"t19-paired.tsv","panel mode reference groups gain win tie loss more same fewer novel median",paired)


def audit(panel,out):
    info=read(out/panel/"retention.tsv")
    result=[]
    for mode in MODES:
        records = [r for r in info if r["mode"]==mode]
        initial = [r for r in records if r["horizon"]=="0"]
        last = [r for r in records if r["horizon"]=="4"]
        check(len(initial)==len(last) and len(records)==5*len(last),"incomplete retention")
        result.append([panel,mode,len(last),collect(last,"legal"),collect(records,"enabled"),
                       collect(last,"active"),sum(int(r["usage"])>0 for r in last),
                       sum(r["usage"]==r["count"] and r["active"]=="0" for r in last),
                       sum(a["legal"]=="1" and b["legal"]=="0" for a,b in zip(initial,last,strict=True)),
                       sum(a["legal"]=="0" and b["legal"]=="1" for a,b in zip(initial,last,strict=True))])
    return result


def resume(out,publish):
    controls=[]
    for panel in PILOTS+("d10",):
        rows = read(publish/f"t19-{panel}-finish.tsv")
        steps = defaultdict(list)
        for q in read(out/panel/"resume-paths.tsv"):
            chain=steps[q["root"]]
            check(int(q["step"])==len(chain) and digest(out/q["path"])==q["target"] and
                  (not chain or chain[-1]["target"]==q["source"]),"broken TBR ledger")
            chain.append(q)
        for r in rows:
            expected=steps[r["replay"]]
            check(len(expected)==int(r["scans"]) and collect(expected,"work")==int(r["work"]) and
                  r["sha256"]==expected[-1]["target"] and r["start"]==expected[0]["price"] and
                  r["final"]==expected[-1]["best"]==expected[-1]["price"],"incomplete continuation")
        for mode in MODES:
            cases = [r for r in rows if r["mode"]==mode]
            controls.append([panel,mode,len(cases),*(collect(cases,k) for k in ("start","scans","work","final")),
                             sum(r["final"]=="629" for r in cases)])
    table(publish/"t19-finish.tsv","panel mode groups source scans work terminal at629",controls)


def main(root,out,publish):
    check(assignments(out,FILES)==(out/"forecast.sha256").read_text(),"forecast drift")
    data,comparisons,checks,dynamics=[],[],[],[]
    for panel in ALL:
        e=Alignment(root,panel)
        def indexed(name):
            r=read(out/panel/(name+".tsv"))
            check(len(r)==len(MODES)*24,"missing plans")
            return {(int(x["group"]),int(x["step"]),x["mode"]):x for x in r}
        steps=indexed("steps")
        snapshots=indexed("snapshots")
        data.extend(steps.values())
        for g in range(6):
            verify_group(e,out,panel,g,steps,snapshots,comparisons,checks)
        dynamics.extend(audit(panel,out))
        print("verified replan",panel,flush=True)
    summarize(publish,data,comparisons,checks,dynamics)
    resume(out,publish)


if __name__=="__main__":
    cli=ArgumentParser(description=__doc__)
    for x in ("source","out","publish"):
        cli.add_argument(x,type=Path)
    opt=cli.parse_args()
    main(opt.source,opt.out,opt.publish)
