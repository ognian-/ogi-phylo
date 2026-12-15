"""python3 -B docs/atg/retention_aliases.py LONGITUDINAL [--split held] > aliases.tsv

Read-only feature audit. Each arm counts its own panels, including repeated
prefixes. 'fork' counts each sampled (founder,slot) parent once. Do not sum
arms. All scores apply frozen direct and rank tokens to the SAME panel, before
any owner-change veto. No counterfactual downstream scores are inferred.

Denominators per row:
* eligible rights: seen before, prior nonzero old signed parts or EMA, moved
  on a matched edge. prior_D and moved_D restrict these to mixed gain D.
  matched counts rights with shared partners. Births/losses are not motion.
* pairs of eligible rights: same12 counts equal current vectors. Of these,
  different16 differ in pooled history and split counts unequal rank scores
  among them. equal28 counts the remainder. For equal28, now and old count
  pairs comparable at a shared third lineage, diff counts differing signed
  triples there. Old requires all three lineages in both adjacent panels.
  Either endpoint is excluded as partner. Unknowns never become zeros.
* nonempty panels: either abstention (top score <=0), one-sided abstention
  and action changes. Contested panels (>=2 eligible) admit order or top
  changes. Swap requires both tokens to choose positive but different rights.
"""

import argparse
import csv
import json
import sys
from collections import Counter, defaultdict
from itertools import combinations
from pathlib import Path


def field(p):
    keys = {r["mark"]: (r["hi"], r["lo"]) for r in p["rights"]}
    count = Counter(keys.values())
    z = {k: {} for k in keys.values() if count[k] == 1}
    for i, j, a, b, c in p["pairs"]:
        x, y = keys[i], keys[j]
        if x in z and y in z:
            d = a + b - p["baseline"] - c
            z[x][y], z[y][x] = (d, a - c, b - c), (d, b - c, a - c)
    return z


def measure(p, prev, now, models):
    rows = {r["mark"]: r for r in p["rights"] if r["cost"] == p["baseline"]}
    f = {m: r["features"] for m, r in rows.items()}
    c = Counter(panels=1, nonempty=bool(f), contested=len(f) >= 2, eligible=len(f))
    keys = {m: (r["hi"], r["lo"]) for m, r in rows.items()}
    for i, x in f.items():
        c["seen"] += x[12] > 0
        c["prior"] += any(x[18:24] + x[26:])
        c["prior_D"] += any(x[18:20] + x[26:])
        c["matched"] += x[14] > 0
        c["moved"] += x[24] > 0
        old = prev.get(keys[i], {})
        c["moved_D"] += any(
            b in old and old[b][0] != v[0] for b, v in now.get(keys[i], {}).items()
        )
    ties = ("triple_best", "triple_sum", "pair_best", "pair_sum")
    fallback = {m: tuple(-r[k] for k in ties) + (m,) for m, r in rows.items()}
    orders, picks, scores = [], [], {}
    for name, w in models.items():
        scores[name] = {
            m: w[0] + sum(a * b for a, b in zip(w[1:], x, strict=True))
            for m, x in f.items()
        }
        order = sorted(rows, key=lambda m, s=scores[name]: (-s[m], fallback[m]))
        orders.append(order)
        pick = order[0] if order and scores[name][order[0]] > 0 else None
        picks.append(pick)
        c[name + "_abstain"] += bool(f) and pick is None
    c["order_change"] += orders[0] != orders[1]
    c["top_change"] += orders[0][:1] != orders[1][:1]
    c["one_abstain"] += picks.count(None) == 1
    c["swap"] += None not in picks and picks[0] != picks[1]
    c["action_change"] += picks[0] != picks[1]
    for i, j in combinations(f, 2):
        c["pairs"] += 1
        if f[i][:12] != f[j][:12]:
            continue
        c["same12"] += 1
        if f[i] != f[j]:
            c["different16"] += 1
            c["split"] += scores["rank"][i] != scores["rank"][j]
            continue
        c["equal28"] += 1
        x, y = keys[i], keys[j]
        partners = now.get(x, {}).keys() - {x, y}
        for name, z in (("now", now), ("old", prev)):
            partners &= z.get(x, {}).keys() & z.get(y, {}).keys()
            c[name] += bool(partners)
            c[name + "_diff"] += any(z[x][b] != z[y][b] for b in partners)
    return c


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path)
    parser.add_argument("--split", choices=("train", "held"), default="train")
    args = parser.parse_args()
    plan = json.loads((args.folder / "PLAN.json").read_bytes())
    tokens = json.loads((args.folder / "frozen.json").read_bytes())["tokens"]
    models = {n: list(map(int, tokens[n].split(",")[1:])) for n in ("direct", "rank")}
    sums = defaultdict(Counter)
    for case in plan[args.split]:
        base = args.folder / "runs" / case
        draws = base / "draws.json"
        forks = (
            {(d["parent"], d["slot"]) for d in json.loads(draws.read_bytes())}
            if draws.exists()
            else set()
        )
        for arm in sorted(base.iterdir()):
            if not (arm / "RESULT.json").exists() or arm.name == "off":
                continue
            prev = {}
            for slot in range(plan["slots"]):
                p = json.loads((arm / f"retain-{slot:06}.json").read_bytes())
                now = field(p)
                counts = measure(p, prev, now, models)
                prev = now
                counts["founders"] += slot == 0
                for family in ("all", case.split("-")[0]):
                    sums[family, arm.name].update(counts)
                    if (arm.name, slot) in forks:
                        sums[family, "fork"].update(counts)
    columns = (  # noqa: SIM905
        "founders panels nonempty contested eligible seen matched prior prior_D moved moved_D "
        "pairs same12 different16 split equal28 now now_diff old old_diff order_change top_change "
        "direct_abstain rank_abstain one_abstain swap action_change"
    ).split()
    out = csv.writer(sys.stdout, delimiter="\t", lineterminator="\n")
    out.writerow(["family", "arm", *columns])
    for key, c in sorted(sums.items()):
        out.writerow([*key, *(c[n] for n in columns)])


if __name__ == "__main__":
    main()
