"""A20.1 post-scan projection retention after equal work."""
from argparse import ArgumentParser
from collections import defaultdict
from hashlib import sha256
from pathlib import Path
from a19_chai import check, read, result, table


def rank(out, wave=False):
    key = "chai-wave-" if wave else "chai-"
    measurements = read(out/(key + ("scan-runtime.tsv" if wave else "runtime.tsv")))
    work = defaultdict(int)
    for r in measurements:
        work[r["case"]] += int(r["work"])
    rows = []
    summary = defaultdict(lambda: [0]*5)
    for label in work:
        if label in ("cube","strict","duplicate"):
            continue
        base = out/label
        trial = [{k:int(v) for k,v in row.items()} for row in read(base/"pivot-scan.tsv")]
        check(all(not t["contradiction"] for t in trial), f"unexpected contradictory trial {label}")
        if not trial:
            continue
        added = defaultdict(set)
        ruled = defaultdict(set)
        for t in read(base/"pivot-cuts.tsv"):
            added[int(t["trial"])].add(t["mask"])
        for t in read(base/"pivot-options.tsv"):
            if t["kept"]=="0":
                ruled[int(t["trial"])].add((int(t["block"]),int(t["option"])))
        pools = []
        if label in ("d7-free","d8-free","d9-free"):
            pools.append("all-tight")
        if label.endswith("-hierarchy"):
            pools.append("hierarchy")
        if label.endswith("-witness"):
            pools.append("witness")
        if label.startswith("d10-") and not label.endswith("witness"):
            pools.append("A19-signed")
        if wave:
            pools.append("wave")
        if label=="p4":
            pools.append("Chai")
        if not pools:
            pools.append("pinned")
        effects = {i:(len(added[i]),len(ruled[i])) for i in range(len(trial))}
        check(all(effects[i]==(r["added"],r["excluded"]) for i,r in enumerate(trial)), "duplicated consequences")
        menu = {
            "enumeration":lambda i:(-i,),
            "shuffle":lambda i:(sha256(f"A20-{label}-{i}".encode()).digest(),),
            "charge":lambda i:(trial[i]["upper"],),
            "raw":lambda i:(trial[i]["raw_bridges"],),
            "bridge":lambda i:(trial[i]["extra_bridges"],),
            "cuts":lambda i:effects[i],
            "options":lambda i:effects[i][::-1],
            "greedy":lambda i:(len(added[i]-cuts),len(ruled[i]-options)),
        }
        winner = result(base).get("preferred_trial")
        for policy,priority in menu.items():
            selected = []
            cuts,options = set(),set()
            for k in range(min(8,len(trial))):
                i = max((i for i in range(len(trial)) if i not in selected),key=priority)
                selected.append(i)
                cuts.update(added[i])
                options.update(ruled[i])
                if policy=="cuts" and not k:
                    check(i==winner, "native ranking differs")
                for limit in [1,8]:
                    if k+1 != min(limit,len(trial)):
                        continue
                    rows.append((label,limit,policy,len(cuts),len(options),work[label],",".join(map(str,selected))))
                    for pool in pools:
                        s = summary[pool,limit,policy]
                        for j,v in enumerate((1,len(selected),len(cuts),len(options),work[label])):
                            s[j] += v
    table(out/(key+"ranking.tsv"),"case cap policy cuts options work ordered_trials",rows)
    table(out/(key+"policies.tsv"),"group cap policy cases retained cuts options work",
          [(*k,*v) for k,v in summary.items()])


if __name__=="__main__":
    cli=ArgumentParser(description=__doc__)
    cli.add_argument("out",type=Path)
    cli.add_argument("--wave",action="store_true")
    args=cli.parse_args()
    rank(args.out,args.wave)
