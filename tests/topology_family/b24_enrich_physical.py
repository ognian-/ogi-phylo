"""Audit donor IDs and score actual crossed, reciprocal and whole trees."""
from collections import Counter, defaultdict
from pathlib import Path
import csv
import sys
import time

from a15_founder import Experiment, proper
from b18_rectangles import table
from b23_enrich_orphans import chart


def physical_id(row, side):
    return int(row[side+"s"]), int(row[side+"p"])


def audit_ids(x, charts, rows):
    novel = set()
    seen = {}
    arms = Counter()
    for r in rows:
        mask = int(r["span"],16)
        parts = []
        for side in "lu":
            k = physical_id(r,side)
            ids = tuple(int(r[side+f]) for f in ("parent","c","x","y","z"))
            expected = (*ids, int(r[side+"cost"]))
            assert seen.setdefault(k,expected) == expected
            labels = charts[k[0]][0]
            p,c,a,y,z = (labels[i] for i in ids)
            assert a | z == mask and a | y == c and c | z == p
            assert not (a & y or c & z)
            parts.append((min(a,z), max(a,z), y))
        crossed = physical_id(r,"l") != physical_id(r,"u")
        if crossed:
            assert r["fresh"] == "3" and r["arm"] in "CFMX"
            assert parts[0][0] != parts[1][0] and parts[0][2] != parts[1][2]
            novel.add((parts[0][0],parts[0][1],parts[1][2]))
            arms[r["arm"]] += 1
        else:
            assert r["arm"] not in "CFMX"
        assert int(r["price"]) == 629 or r["arm"] == "F"
    for source,file in enumerate(("stale.tsv","fresh.tsv")):
        labels = charts[source][0]
        with (x/file).open("rb") as stream:
            next(stream)
            for row in stream:
                f = row.split(b"\t",8)
                k = source,int(f[0])
                if k in seen:
                    assert seen.pop(k) == tuple(map(int,f[1:7]))
                # A pair of unowned rules observed together must have
                # charged both, whichever history supplied the draw.
                if f[7] != b"3":
                    continue
                a,y,z = (labels[int(i)] for i in f[3:6])
                assert (min(a,z),max(a,z),y) not in novel
    assert not seen and arms["C"] == arms["F"] == arms["M"] > 0
    return arms


def run(x,root,wait):
    e=Experiment(root)
    b=root/"larch3-A23-B23.7YViPMG3/enrichment"
    charts=[chart(b/name/"restricted.tsv") for name in ("full","wave")]
    if wait:
        while not (x/"workspace.tsv").is_file() or not (x/"workspace.tsv").stat().st_size:
            time.sleep(3)
    rows=table(x/"origins.tsv")
    arms=audit_ids(x,charts,rows)
    samples=defaultdict(set)
    folder=x/"literal"
    folder.mkdir(exist_ok=True)
    records=[]
    picked=Counter()

    def inside(source,i):
        labels,first,_=charts[source]
        if first[i] is None:
            return e.tips[labels[i]]
        a,b = first[i]
        t=e.join(inside(source,a),inside(source,b))
        assert t.mask==labels[i]
        return t

    def exterior(source,p,t):
        labels,_,up=charts[source]
        while up[p] is not None:
            assert labels[p]==t.mask
            p,b=up[p]
            t=e.join(t,inside(source,b))
        assert t.mask==e.full
        return t

    for r in rows:
        arm=r["arm"]
        pair=r["ls"]+r["us"]
        key=arm,pair,int(r["price"])>629,max(int(r["lcost"]),int(r["ucost"]))>629
        if picked[key] >= 1:
            continue
        picked[key]+=1
        donors=[]
        for side in "lu":
            source=int(r[side+"s"])
            p,c,a,y,z=[int(r[side+f]) for f in ("parent","c","x","y","z")]
            l,mid,q=(inside(source,j) for j in (a,y,z))
            child=e.join(l,mid)
            assert child.mask==charts[source][0][c]
            old=exterior(source,p,e.join(child,q))
            assert e.score(old)==629
            samples[629].add(proper(old))
            lower=e.join(l,q)
            assert lower.mask==int(r["span"],16)
            donors.append((source,p,lower,mid))
        scores=[]
        for a,b in ((0,0),(1,1),(0,1),(1,0)):
            source,p,_,y=donors[b]
            graft=exterior(source,p,e.join(donors[a][2],y))
            score=e.score(graft)
            assert score>=629
            samples[score].add(proper(graft))
            if a==0 and b==1:
                e.export(graft, folder/f"{arm}-{r['i']}.pb")
            scores.append(score)
        assert scores[:3]==[int(r[k]) for k in ("lcost","ucost","price")]
        records.append([arm,r["i"],pair,r["lp"],r["up"],*scores])
    e.verify(samples)
    with (x/"literal.tsv").open("w") as stream:
        writer=csv.writer(stream,delimiter="\t",lineterminator="\n")
        writer.writerow("arm i sources lower_probe upper_probe first second purchased reciprocal".split())
        writer.writerows(records)
    with (x/"checks.tsv").open("w") as stream:
        print("origins\tC\tF\tM\texamples\tsankoff",file=stream)
        print(len(rows),arms["C"],arms["F"],arms["M"],len(records),e.work["verified"],sep="\t",file=stream)


if __name__=="__main__":
    if not __debug__:
        sys.exit("assertions required")
    run(Path(sys.argv[1]), Path(sys.argv[2]), "--wait" in sys.argv)
