"""Audit one-column arity refusals and a lower bound for disjoint REFINE grammars."""
from collections import Counter
from functools import cache
from itertools import product
from math import comb, prod
from pathlib import Path
from tempfile import TemporaryDirectory
import json
import sys

from campaign import table
from grammar import Writer, read_tree
from optimal import brute, check, literal
from s31_repair import OPTIONS, double, expand, invoke


@cache
def roots(sizes):
    """Fitch sets and counts for all named subtrees at costs up to three."""
    if sum(sizes) == 1:
        return {(1 << sizes.index(1), 0): 1}
    counts = Counter()
    for a in product(*(range(k+1) for k in sizes)):
        b = tuple(k-i for k,i in zip(sizes,a))
        if a > b or not sum(a):
            continue
        ways = prod(comb(k,i) for k,i in zip(sizes,a))
        if a == b:
            check(not ways%2, "unordered tie")
            ways //= 2
        for (x,u),nx in roots(a).items():
            for (y,v),ny in roots(b).items():
                cost = u+v+int(not x&y)
                if cost <= 3:
                    counts[x&y or x|y,cost] += ways*nx*ny
    return counts


def optimum(sizes):
    floor = sum(k>0 for k in sizes[1:])
    counts = Counter()
    for (mask,price),ways in roots(sizes).items():
        counts[price+int(not mask&1)] += ways
    check(min(counts) == floor, "one-site minimum")
    return floor,counts[floor]


def source(w, sizes):
    tips = "".join(x*n for x,n in zip("ACGT",sizes))
    src = w/"input.pb"
    src.write_bytes(literal("A",[(f"t{i:03d}",x) for i,x in enumerate(tips)]))
    return src, tips


def boundary(tool,dest):
    records = []
    increased = []
    for c in range(18):
        for g in range(min(c,17-c)+1):
            for t in range(min(g,17-c-g)+1):
                sizes = (17-c-g-t,c,g,t)
                score,count = optimum(sizes)
                row = [*sizes,score,count]
                with TemporaryDirectory() as work:
                    w = Path(work)
                    src,_ = source(w,sizes)
                    for tag in ("direct","decompose"):
                        out = w/tag
                        args = ["--source",src,"--direct",*OPTIONS,"--work","60000000"]
                        if tag=="decompose":
                            args.append("--decompose")
                        r = invoke(tool,["optimal-topologies","--out",out,*args],
                                   ("work limit reached","region exceeds 16 units"))
                        if not r["complete"]:
                            check(not out.exists(),"incomplete output published")
                            row += ["arity" if "16 units" in r["error"] else "work",r["work"],"-"]
                            if row[-3]=="work":
                                args[args.index("--work")+1] = "1000000000"
                                r = invoke(tool,["optimal-topologies","--out",out,*args])
                                check(invoke(tool,["verify-topologies","--result",out,*args])["complete"],
                                      "larger replay")
                                z = json.loads((out/"RESULT.json").read_bytes())
                                check(z["global_coverage"] and z["minimum_changes"] == score and
                                      int(z["represented_trees"]) == count, str(sizes))
                                increased.append((*sizes,tag,count,r["work"],z["chart_work"],z["replay_work"]))
                            continue
                        check(invoke(tool,["verify-topologies","--result",out,*args])["complete"],
                              "failed one-site replay")
                        z = json.loads((out/"RESULT.json").read_bytes())
                        check(z["global_coverage"] and z["minimum_changes"] == score and
                              int(z["represented_trees"]) == count, str(sizes))
                        row += ["ok",r["work"],len((out/"grammar.tsv").read_text().splitlines())-1]
                records.append(row)
    check(len(records)==237 and all(r[6]==r[9]=="ok" for r in records if r[5]<=1),
          "incomplete boundary control")
    for k in (6,9):
        print(len(records),Counter(row[k] for row in records),flush=True)
    table(dest/"s31-boundary.tsv","A C G T score trees direct work nodes decompose new_work new_nodes",records)
    table(dest/"s31-larger.tsv","A C G T mode trees work chart replay",increased)


def singleton(a,c,pins):
    """a includes the UA. Generate positive, pairwise disjoint cylinders."""
    n = a+c
    w = Writer(n,pins)
    w.lines[0] = w.lines[0][:-1]+"2"
    ua,g = 1<<n,1<<(n-1)
    whole = 2*ua-1
    small = ua | ((1<<(a-1))-1)
    big = whole ^ small ^ g
    if a>c:
        small,big = big,small

    @cache
    def refine(ids):
        if len(ids)==1:
            return ids[0]
        return w.add("join" if len(ids)==2 else "refine",*ids)

    def part(*sides):
        # Orient each prescribed edge away from the unary ancestor.
        clusters = {whole^s if s&ua else s for s in sides}
        live = {1<<i:i for i in range(n)}
        for m in sorted(clusters | {ua-1}):
            units = sorted(x for x in live if x&m==x)
            check(sum(units)==m, "crossing split")
            live[m] = refine(tuple(live.pop(x) for x in units))
        return live[ua-1]

    # Either the small color is intact, or G has a nonempty proper
    # subset of it on the branch that points away from the big color.
    choices = [part(small)]
    x = (small-1)&small
    while x:
        choices.append(part(big,x,x|g))
        x = (x-1)&small
    w.add("choice",*choices)
    explicit = {(m if m&g else whole^m)^g for m in w.masks}
    for side in (small,big):
        hits = sum(bool(x) and x!=side and (side&x)==x for x in explicit)
        check(hits==(2**side.bit_count()-2 if side==small else 0),"unexpected split inventory")
    return w


def spotcheck(tool,dest):
    log = []
    for n in [4,5,6,7,17]:
        for a in range(2,n-1):
            c = n-a
            sizes = a-1,c,1,0
            count = (2*n-3)*double(a)*double(c)
            check(optimum(sizes)==(2,count),"insertion count")
            work = dest/f"singleton-{a}-{c}"
            work.mkdir()
            src,tips = source(work,sizes)
            w = singleton(a,c,read_tree(src)[3])
            path = work/"grammar.tsv"
            path.write_text(w.text())
            total,_,language,_ = expand(work,n,n<=7,set())
            check(total==count and (n>7 or (2,language)==brute("A",tips)), "positive union")
            job = work/"queries"
            args = ["--source",src,"--grammar",path,"--samples","64","--seed","31",*OPTIONS,
                    "--work","300000000"]
            invoke(tool,["query-grammar","--out",job,*args])
            invoke(tool,["verify-grammar","--result",job,*args])
            r = json.loads((job/"RESULT.json").read_bytes())
            check(int(r["distinct_topologies"])==count and r["declared_score"]==2,
                  "query count")
            first = (1<<(a-1))-1
            second = ((1<<(n-1))-1)^first
            samples = (job/"samples.tsv").read_text().splitlines()
            check(len(samples)==64, "sample budget")
            for entry in samples:
                masks = {int(x,16) for x in entry.split("\t")[1].split(",")}
                check(len(masks)==n-2 and (second in masks or (((1<<n)-1)^first) in masks),
                      "sample without a monochromatic split")
            log.append((n,a,c,count,2**min(a,c)-2,len(w.masks)-n,r["grammar_sha256"]))
    table(dest/"s31-singleton.tsv","n A_with_UA C trees required_masks internal_nodes grammar",log)


if __name__=="__main__":
    tool,dest = map(Path,sys.argv[1:])
    boundary(tool,dest)
    spotcheck(tool,dest)
