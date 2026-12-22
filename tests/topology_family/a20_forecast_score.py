"""Matched signed opportunities. Restriction changes prices, never the questions asked."""
import argparse
from collections import Counter, defaultdict
from pathlib import Path
from a19_repack import ARCHIVES, check, parse, records, table
from a19_repack_rows import Bank
from a19_repack_branch import TRIAL, count, ledger
from a20_forecast import A19, BUDGET, METHODS
from a20_forecast_panels import panels
from a20_forecast_probe import held
from a20_forecast_verify import Certify

CONTROLS = ("none","all","only335","no335")
ARMS = (*CONTROLS,*METHODS,*(m+"1" for m in METHODS))


def addr(row):
    return int(row["box"]),int(row["piece"]),row["path"]


def locks(cert, run, label, panel, limit):
    choices = {}
    for r in records(run / f"lock-{label}.tsv"):
        key = addr(r)
        check(key not in choices,"duplicate forecast")
        purchase = {"none":set(),"all":set(cert.pairs),"only335":cert.known,
                    "no335":set(cert.pairs)-cert.known}
        for m in METHODS:
            ids = list(map(int,r[m].split(",")))
            check(len(set(ids))==BUDGET==len(ids) and set(ids)<=cert.pairs.keys(),"invalid purchase")
            purchase[m] = set(ids)
            purchase[m+"1"] = {ids[0]}
        choices[key] = purchase
    check(list(choices)==sorted(panel,key=lambda k:(-panel[k][2],k))[:limit],"changed parent set")
    return choices


def child_counts(panel, roots, children):
    base = Counter()
    outside = sum(row[2] for k,row in panel.items() if k not in roots)
    for k,item in children.items():
        if k in panel:
            if k not in roots:
                check(item==panel[k],"changed outside parent")
                continue
            parent = k
        else:
            parent = (*k[:2],k[2].rsplit(".",1)[0])
            check(parent in roots,"orphan child")
        base[parent] += item[2]
    check(outside + sum(base.values()) == sum(v[2] for v in children.values()),"missing outside mass")
    return base,outside


def end_count(bank, key, parent, base, tests, fresh):
    need,ban,mass,_ = parent
    failed = set().union(*(s for row,s in tests))
    cache = {}

    def size(required, forbidden):
        if (required,forbidden) not in cache:
            cache[required,forbidden] = count(bank.proof.n,required,forbidden)
        return cache[required,forbidden]

    if fresh:
        for method in ARMS:
            retained = [row for row,s in tests if method not in s]
            cuts = need.union(*(parse(r["absent"]) for r in retained if r["question"]=="single"))
            bundles = [parse(r["absent"]) for r in retained if r["question"]=="bundle"]
            best = min(bundles,key=len,default=None)
            check(best is None or all(best<=b for b in bundles),"probe nesting")
            total = size(cuts,ban)
            if best and best.isdisjoint(cuts):
                total -= size(cuts,ban|best)
            yield method,total,mass if method in failed else total
        return
    omissions = [(r,s) for r,s in tests if r["question"]!="first"]
    final = omissions[-1:] + [(r,s) for r,s in tests if r["question"]=="first"]
    for method in ARMS:
        extra = 0
        for row,dropped in final:
            if method in dropped:
                extra += size(need|parse(row["present"]),ban|parse(row["absent"]))
        total = base[key]+extra
        check(total<=mass,"lost disjointness")
        yield method,total,mass if method in failed else base[key]


def process(bank, run, label, path, limit, panel, refit):
    fresh = label=="probe"
    cert = Certify(bank,run,label,refit)
    policy = locks(cert,run,label,panel,limit)
    strict,loss,lp,pivots,uses = (Counter() for _ in range(5))
    failures,questions = [],defaultdict(list)
    if fresh:
        expected = records(run/"plan-probe.tsv")
        base,outside = {},0
    else:
        base,outside = child_counts(panel,policy,ledger(path,label))
    lines = 0
    for line,r in enumerate(records(path/f"trials-{label}.tsv",TRIAL.split()),1):
        key = addr(r)
        if fresh:
            e = next(expected)
            check(all(e[x]==r[x] for x in e) and r["present"]=="-","changed prospective probe")
        lines += 1
        part,lost = cert.test(line,panel[key],r,policy[key],fresh)
        for method,(solves,iters) in cert.methods.items():
            lp[method] += solves
            pivots[method] += iters
        if r["strict"]!="1":
            continue
        strict[key] += 1
        questions[key].append((r,lost))
        if "none" in lost:
            pair_tags = ",".join(bank.labels[j] for j in sorted(part))
            failures.append((label,line,*key,r["question"],pair_tags,
                             *(int(m not in lost) for m in ARMS)))
        for method,keep in policy[key].items():
            loss[key,method] += int(method in lost)
            uses[method] += len(keep & part.keys())
    if fresh:
        check(next(expected,None) is None,"unfinished probes")
    cert.close()
    panel_mass = sum(panel[k][2] for k in policy)
    result,stop = Counter(),Counter()
    parents = []
    for key in policy:
        answers = list(end_count(bank,key,panel[key],base,questions[key],fresh))
        lower = next(n for m,n,_ in answers if m=="all")
        upper = next(n for m,n,_ in answers if m=="none")
        for method,n,cut in answers:
            check(lower<=n<=upper<=panel[key][2],"nonmonotone cover")
            result[method] += n
            stop[method] += cut
            parents.append((label,*key,method,strict[key],loss[key,method],panel[key][2],n,cut))
    summary = []
    for method in ARMS:
        checks = sum(len(policy[k][method]) for k in policy)
        missed = sum(loss[k,method] for k in policy)
        families = {k[:2] for k in policy if loss[k,method]}
        boxes = {k[0] for k in families}
        summary.append((label,method,len(policy),checks,lines,sum(strict.values()),len(failures),len(failures)-missed,
                        len(families),len(boxes),uses[method],lp[method],pivots[method],
                        f"{result[method]/panel_mass:.12g}",f"{stop[method]/panel_mass:.12g}",
                        panel_mass,result[method],stop[method],outside+result[method]))
    print(label,lines,sum(strict.values()),len(failures),[(r[1],r[7],r[13]) for r in summary[:10]],flush=True)
    return summary,failures,parents


def run_all(bank,run,a19,proof,refit):
    summary,failures,parents = [],[],[]
    all_panels = list(panels(bank,run,a19))
    all_panels.append((9,"probe",run,49,held(a19)))
    for k,label,path,limit,panel in all_panels:
        if k==8 and proof:
            path = proof
        left,right,rows = process(bank,run,label,path,limit,panel,refit)
        summary.extend(left)
        failures.extend(right)
        parents.extend(rows)
    table(run/"d10-forecast.tsv","wave method parents seats trials strict necessary recovered missed_roots "
          "missed_boxes used refits pivots fraction fallback initial retained stop whole",summary)
    table(run/"d10-forecast-losses.tsv","wave trial box piece path question positive "+" ".join(ARMS),failures)
    table(run/"parents.tsv","wave box piece path method strict missed mass retained stop",parents)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("out",type=Path)
    parser.add_argument("--data",type=Path,default=ARCHIVES)
    parser.add_argument("--proof",type=Path)
    parser.add_argument("--refit",action="store_true")
    args = parser.parse_args()
    bank = Bank(args.data)
    run,a19 = args.out,args.data/A19
    run_all(bank,run,a19,args.proof,args.refit)


if __name__=="__main__":
    main()
