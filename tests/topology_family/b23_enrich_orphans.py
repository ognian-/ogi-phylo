"""Independently replay both reciprocal grafts where no neutral offer exists."""
from collections import defaultdict
import csv
from pathlib import Path
import sys
from a15_founder import Experiment, proper
from b18_rectangles import table


def chart(path):
    # The first incoming product at the highest numbered parent was
    # chosen in descending order. Recover that choice in an ascending pass.
    labels, first, up = [], [], []
    with path.open("rb") as stream:
        next(stream)
        for line in stream:
            state, mask, _, body = line[:-1].split(b"\t")
            i = len(labels)
            assert int(state) == i
            labels.append(int(mask,16))
            first.append(None)
            up.append(None)
            if body == b"-":
                continue
            for item in body.split(b","):
                a, b = map(int,item.split(b"/"))
                if first[i] is None:
                    first[i] = a, b
                if up[a] is None or up[a][0] != i:
                    up[a] = i, b
                if up[b] is None or up[b][0] != i:
                    up[b] = i, a
    return labels, first, up


def run(x, root):
    grammar = root / "larch3-A22-B22.UlN4aieW/enrichment/full/restricted.tsv"
    grid = {r["middle"]: r for r in table(x/"grid.tsv") if int(r["neutral_weight"]) == 0}
    assert len(grid) == int(table(x/"forecast.tsv")[0]["no_whole"]) > 0
    chosen = {}
    with (x/"selected.tsv").open() as stream:
        for r in csv.DictReader(stream,delimiter="\t"):
            if r["arm"] == "X" and r["middle"] in grid:
                chosen[int(r["i"])] = r
    with (x/"individual.tsv").open() as stream:
        for q in csv.DictReader(stream,delimiter="\t"):
            if q["arm"] == "X" and int(q["i"]) in chosen:
                chosen[int(q["i"])]["isolated"] = int(q["solo"])
    assert len(chosen) == len(grid)
    e = Experiment(root)
    labels, first, up = chart(grammar)
    samples = defaultdict(set)
    records = []
    folder = x/"literal"
    folder.mkdir(exist_ok=True)

    def inside(i):
        if first[i] is None:
            return e.tips[labels[i]]
        a, b = first[i]
        t = e.join(inside(a),inside(b))
        assert t.mask == labels[i]
        return t

    def exterior(p,t):
        while up[p] is not None:
            assert labels[p] == t.mask
            p,b = up[p]
            t = e.join(t,inside(b))
        assert labels[p] == t.mask == e.full
        return t

    for i,r in chosen.items():
        donors = []
        for side in ("lo_", "hi_"):
            p,c,a,y,z = [int(r[side+v]) for v in "pcxyz"]
            triplet = inside(a),inside(y),inside(z)
            child = e.join(*triplet[:2])
            assert child.mask == labels[c]
            old = exterior(p,e.join(child,triplet[2]))
            assert e.score(old) == 629
            samples[629].add(proper(old))
            lower = e.join(triplet[0],triplet[2])
            assert lower.mask == int(r["middle"],16)
            donors.append((p, lower, triplet[1]))
        prices = []
        for a,b in ((0,0),(1,1),(0,1),(1,0)):
            p,_,y = donors[b]
            graft = exterior(p,e.join(donors[a][1],y))
            score = e.score(graft)
            assert score >= 629
            samples[score].add(proper(graft))
            if a == 0 and b == 1:
                e.export(graft, folder / f"orphan-{i}.pb")
            prices.append(score)
        assert prices[:3] == [int(r[k]) for k in ("lo_cost","hi_cost","cost")]
        assert min(prices[:2]) > prices[2] == 629
        row = grid[r["middle"]]
        records.append([i,r["lo_probe"],r["hi_probe"],r["middle"],row["draws"],row["whole"],
                        *prices,r["isolated"]])
    e.verify(samples)
    with (x/"orphans.tsv").open("w") as stream:
        writer=csv.writer(stream,delimiter="\t",lineterminator="\n")
        writer.writerow("i lower_probe upper_probe middle draws intact first second crossed reverse isolated".split())
        writer.writerows(records)
    print("B23 unsatisfied whole draws", len(records), "Sankoff", e.work["verified"])


if __name__=="__main__":
    if not __debug__:
        sys.exit("assertions required")
    run(*map(Path,sys.argv[1:]))
