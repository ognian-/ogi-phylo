"""Reconcile independent product/colour counts, verify named witnesses and write compact tables."""
import csv
import json
from collections import Counter
from pathlib import Path
import sys
from a15_founder import Experiment
from b17_rectangles import digest
from b18_rectangles import membership, table
from signals import measurements


def pins(work):
    totals = table(work / "attribution.tsv")[0]
    old = int(totals["old"])
    total = int(totals["total"])
    cohort = [int(x) for x in table(work / "cohort.tsv")[0].values()]
    assert cohort[0] == old and sum(cohort) == total
    queries = table(work / "compatibility.tsv")
    for score in (629, 630):
        purchases = sum(int(r["bought"]) for r in table(work / "prices.tsv") if int(r["joint"]) == score)
        groups = [r for r in queries if int(r["physical"]) == score]
        assert sum(int(r[k]) for r in groups for k in ("unavailable", "joint", "conflict", "capped")) == purchases
    assert int(table(work / "uphill-paired.tsv")[0]["count"]) > 0
    assert all(int(r["capped"]) == 0 for r in queries)
    active = table(work / "uphill.tsv")
    high = [r for r in queries if int(r["physical"]) == 630]
    assert len(active) == sum(int(r["joint"]) + int(r["conflict"]) for r in high)
    assert sum(int(r["joint"]) for r in active) == sum(int(r["joint"]) for r in high)
    outcomes = {int(r["package"]):int(r["joint"]) for r in active}
    assert len(outcomes) == len(active)
    by_endpoint = {}
    with (work / "paths.tsv").open() as stream:
        for i, r in enumerate(csv.DictReader(stream, delimiter="\t")):
            if int(r["price_joint"]) != 630:
                continue
            key = (r["price_a"], r["price_b"])
            by_endpoint.setdefault(key, Counter())[outcomes.pop(i, -1)] += 1
    assert not outcomes
    with (work / "endpoints.tsv").open("w") as stream:
        print("left", "right", "joint", "unavailable", "conflict", "cooccur", sep="\t", file=stream)
        for (a, b), c in sorted(by_endpoint.items()):
            print(a, b, 630, c[-1], c[0], c[1], sep="\t", file=stream)
    proofs = [r["kind"]+".pb" for r in table(work / "witnesses.tsv")]
    assert {"same-package.pb", "uphill-package.pb"} <= set(proofs)
    with (work / "pins.tsv").open("w") as stream:
        print("file","sha256",sep="\t",file=stream)
        for file in ("A.tsv","B.tsv","paths.tsv","packages.tsv","prices.tsv","witnesses.tsv",
                     "updates/menu-updates.tsv","updates/restricted.tsv","updates/restricted.pb",
                     "attribution.tsv","activation.tsv","paired.tsv","product.tsv","checks.json",
                     "uphill-paired.tsv","cohort.tsv","compatibility.tsv","uphill.tsv","endpoints.tsv",*proofs):
            print(file,digest(work/file),sep="\t",file=stream)


def main(work, root):
    a19 = root / "larch3-A19-B19.eMcgLgLA"
    third = a19 / "context/third.q.tsv"
    prior = int(table(a19 / "enrichment/third/batches.tsv")[-1]["optimum"])
    full = work / "AB/restricted.tsv"
    product = list(map(int,(work / "product.tsv").read_text().split()))
    t = table(work / "attribution.tsv")[0]
    old, a, b, both, total = map(int,t.values())
    assert old == prior and total == old + a + b + both
    assert product[15:18] == [old,0,total-old]
    assert all(int(r["in_winner"])==int(r["solo"])+int(r["activated_by_other"])
               for r in table(work / "activation.tsv"))
    assert int(table(work / "paired.tsv")[0]["count"])>0
    history = table(work / "updates/menu-updates.tsv")
    assert [int(r["named_count"]) for r in history] == [old,old+a,total]
    assert [int(r["score"]) for r in history] == [629]*3
    costs = {}
    with (work / "meters.tsv").open("w") as stream:
        writer=csv.writer(stream,delimiter="\t",lineterminator="\n")
        writer.writerow("panel score count states rules evaluated_joins work peak_bytes elapsed_ns "
                        "chart_sha256 tree_sha256".split())
        for panel,count in (("old",old),("left",old+a),("right",old+b),("AB",total),
                            ("updates",total),("verify",total)):
            name = panel if panel!="verify" else "updates"
            folder=work/name
            m = table(folder/"batches.tsv")[0]
            info=json.loads((folder/"RESULT.json").read_bytes())
            assert info["score"]==int(m["best"])==629
            assert int(info["named_count"])==int(m["optimum"])==count
            assert info["witness_sha256"]==digest(folder/"restricted.pb")
            meter=json.loads((work / ("updates.verify.json" if panel=="verify" else
                                      name+".produce.json")).read_bytes())
            assert meter["complete"]
            costs[panel]=meter["work"]
            joins = m["joins"] if name!="updates" else sum(int(r["joins"]) for r in history)
            writer.writerow([panel,629,count,m["live_states"],m["live_rules"],joins,
                             meter["work"],meter["peak_bytes"],meter["elapsed_ns"],
                             digest(folder/"restricted.tsv"),info["witness_sha256"]])
    for name in ("restricted.tsv","restricted.pb"):
        assert digest(work / "updates" / name)==digest(work / "AB" / name)
    e=Experiment(root)
    score,_,_,_=measurements(work/"AB/restricted.pb",e.ranks,e.identity,e.columns)
    assert score==629
    trees = {}
    samples = set()
    for i,r in enumerate(table(work / "witnesses.tsv")):
        clades=frozenset(int(m,16) for m in r["clades"].split(","))
        assert len(clades)==295
        samples.add(clades)
        t=e.read(clades)
        assert e.score(t)==629
        e.export(t,work/(r["kind"]+".pb"))
        trees[1<<i]=clades | set(e.tips) | {e.full}
    assert samples
    e.verify({629:samples})
    assert membership(full,trees,e.full)==sum(trees)
    for path in [third,work/"left/restricted.tsv",work/"right/restricted.tsv"]:
        assert membership(path,trees,e.full)==0
    print("ratio",total/prior,"joint gain fraction",both/(total-old),
          "relative sequence cost",costs["updates"]/sum(costs[p] for p in ("old","left","AB")))
    pins(work)
    print("Repriced",len(samples),"joint-only trees",flush=True)


if __name__=="__main__":
    if not __debug__:
        sys.exit("assertions required")
    main(*map(Path,sys.argv[1:]))
