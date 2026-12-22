"""Decompose the matched comparison by original box and omit one box at a time."""
from argparse import ArgumentParser
from collections import Counter
from pathlib import Path
from a19_repack import check, records, table
from a20_allpairs import key
from a23_signed import TRACES


def run(root):
    arms = {(x["split"], x["policy"], key(x)): x for x in records(root/"residual.tsv", TRACES.split())}
    panel = {k for stage,arm,k in arms}
    check(len(panel) == 96 and len(arms) == 20*len(panel), "wrong matched panel")
    rows = []
    for split in ("matched","cap24"):
        for control in ("marginal","conditional+shuffle"):
            def pair(k):
                a, b = arms[split,"conditional",k], arms[split,control,k]
                check(split != "matched" or a["tests"] == b["tests"], "different charges")
                return int(a["mass"]), int(b["mass"])
            for box in sorted({k[0] for k in panel}):
                group = [k for k in panel if k[0]==box]
                other = panel-set(group)
                compare = Counter("win" if a<b else "tie" if a==b else "loss" for a,b in map(pair,group))
                sums = [sum(pair(k)[i] for k in ks) for ks in (group, other) for i in range(2)]
                rows.append((split,control,box,len(group),*(compare[s] for s in ("win","tie","loss")),*sums))
    table(root/"d10-contrasts.tsv","split control box roots wins ties losses conditional other "
          "conditional_without other_without",rows)


if __name__=="__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("work",type=Path)
    run(p.parse_args().work)
