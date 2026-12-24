"""Report frozen work and clock limits, preserving pairs and failed attempts."""
from argparse import ArgumentParser
from collections import defaultdict
from pathlib import Path
from statistics import median

from campaign import table
from optimal import check
from u30_run import rows, STATUS
from u31_check import collect, ints, key

CAPS = {"work":(6,18,54,216),"cpu_ns":(100,500,2000,10000),"wall_ns":(100,500,2000,10000)}
KEY = "panel arm screened rotate"
FIELDS = "cases minimum proof count grammar stopped"
PAIRS = (("sibling",2,1,0), ("direction",3,1,0), ("incumbent",1,"P","start"),
         ("retain",1,"PB","reset"), ("proof",1,"PB","P"))


def run(root, out):
    bounds, comparisons, feedback = defaultdict(list), defaultdict(list), defaultdict(list)
    work, clock = [], []
    for panel in ("synth","real"):
        folder = root/panel
        source = {r["region"]:r for r in rows(folder/"inputs.tsv")}
        labels = {r["region"]:ints(r,"optimum count") for r in rows(folder/"oracle.tsv")}
        records, expires = collect(folder/"ledger.tsv"), collect(folder/"clocks.tsv")
        measures = {}
        for z in rows(folder/"runs.tsv"):
            j = key(z)
            region, arm, screen, rotate = j
            x = source[region]
            opt, count = labels[region]
            k = (x["panel"],arm,screen,rotate)
            series = list(zip(records[j], expires[j], strict=True))
            total = int(z["total"])
            final, cost = series[-1]
            done = z["status"] == "complete"
            quota = int(x["quota"])
            measures[j] = done,total
            work.append((region,*k,z["status"],total,quota, *ints(final, STATUS),
                         *ints(z,"direction domains physical setup proof return products screen omitted nodes rules")))
            clock.append((region,*k,z["status"],*ints(cost,"cpu_ns wall_ns")))
            for axis, caps in CAPS.items():
                for cap in caps:
                    limit = cap*(quota if axis == "work" else 10**6)
                    score, lower = ints(x,"score lower")
                    upper, known, step = int(x["total"]),1,"initial"
                    for row,t in series:
                        bill = int(row["work"]) if axis == "work" else int(t[axis])
                        if bill > limit:
                            break
                        score,lower,_,upper,known = ints(row,STATUS)
                        step = row["step"]
                    check(step != "complete" or (score == lower == opt and known == count == upper),
                          "false completed chart")
                    bounds[(*k,axis,cap)].append((score == opt,score == lower,
                            lower == score and upper == known,step == "complete",step == "refused",
                            total, total if not done else 0))
        for test,pos,enable,disable in PAIRS:
            for j,(done,amount) in measures.items():
                if j[pos] != enable:
                    continue
                other = list(j)
                other[pos] = disable
                old,prior = measures[tuple(other)]
                both = done and old
                comparisons[source[j[0]]["panel"],test].append((
                    done and not old, old and not done, not (old or done), both,
                    both and amount < prior, both and amount == prior, both and amount > prior,
                    amount, prior, amount if both else 0, prior if both else 0))

        controls = {(z["region"],z["prefix"],int(z["active"])):z for z in rows(folder/"returns.tsv")}
        for (region,prefix,active), z in controls.items():
            x = source[region]
            a, b = ints(z,"before after")
            old, new = ints(z,"known union")
            control = controls[region,prefix,0]
            check(ints(z,"paid before known") == ints(control,"paid before known"), "changed paid prefix")
            value, common = ints(control,"after union")
            feedback[x["panel"],prefix,active].append((int(z["paid"]),int(z["work"]),b<a,b==a and new>old,
                    new-old if b==a else 0, b<value,b>value,b==value and new>common,b==value and new<common,
                    new-common if b==value else 0, *ints(z,"proof grammar proof_gain grammar_gain")))
    def summarize(values):
        return [sum(c) for c in zip(*values,strict=True)]
    table(out/"u31-results.tsv",
          "region "+KEY+" status work quota "+STATUS+" direction domains physical setup proof return products screen omitted nodes rules",work)
    table(out/"u31-time.tsv","region "+KEY+" status cpu_ns wall_ns",clock)
    table(out/"u31-limits.tsv", KEY+" cap "+FIELDS+" total_work refused_work median_work",
          [(*k[:4],k[5],len(v),*summarize(v),median(z[-2] for z in v))
           for k,v in bounds.items() if k[4]=="work"])
    table(out/"u31-deadlines.tsv", KEY+" axis ms "+FIELDS,
          [(*k,len(v),*summarize(v)[:5]) for k,v in bounds.items() if k[4]!="work"])
    table(out/"u31-paired.tsv",
          "panel test pairs gained lost neither both cheaper equal dearer total control matched reference",
          [(*k,len(v),*summarize(v)) for k,v in comparisons.items()])
    table(out/"u31-returns.tsv",
          "panel prefix enabled cases prefix_work work improve extend tied_additions win loss more fewer "
          "net_named proof grammar proof_gain grammar_gain",
          [(*k,len(v),*summarize(v)) for k,v in feedback.items()])


if __name__ == "__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("root", type=Path)
    p.add_argument("out", type=Path)
    a = p.parse_args()
    run(a.root,a.out)
