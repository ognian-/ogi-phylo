"""Audit current and frozen blockers on three historical and four live checkpoints."""
from argparse import ArgumentParser
from collections import Counter, defaultdict
from itertools import combinations, product
from pathlib import Path

from a15_founder import check, proper, table, tags
from a15_founder_native import read
from b26_block import Avoid, census
from b26_block_freeze import FILES, opening
from b26_block_native import WORK, controls, observations, verify
from t18_policy import price
from t19_replan import literal_tree
from t20_menu import encode
from t21_menu import uncode
from t24_predict import distribution
from t25_paths import paths
from t25_response_acquire import Physical, writepins
from t26_live import timeline

OLD = Path("larch3-A25-B25.utnRMJaI/temporal")
STUDY = Path("larch3-strassen-xlii-xliii.QQbBzDMh/geometry")
PREFIX = "panel group packet step"
MENU = ("price count factors max_support max_optional optional pairs within "
        "classes mixed_gap mixed_cost mixed_count responses pair finite_pair triple finite_triple "
        "wider finite_wider")
HEADER = {
    "menus": PREFIX+" "+MENU,
    "work": PREFIX+" questions price_checks infeasible_checks witnesses python_pairs "+WORK,
    "labels": PREFIX+" ban width touches original current gap n same_usage",
    "classes": PREFIX+" root width names prices outcomes gap_summary",
    "ties": PREFIX+" ban price count private gap alt boundary",
    "witnesses": PREFIX+" ban gap n price key clades",
    "literal": "tips signals width blockers queries finite direct repair",
}


def subsets(b):
    for k in range(1, len(b)+1):
        yield from combinations(b, k)


def signature(hist):
    return ",".join(f"{k}={n}" for k, n in sorted(hist.items(), key=lambda p: str(p[0])))


def chunks(factors):
    for f in factors:
        for mask in f.minimal:
            yield f.root, [tuple(sorted(t)) for t in product(*f.labels(mask))]


def incidence(ban, answers):
    # The normalized joint usage distribution is determined by the number
    # of surviving winners for every subset deletion (Boolean inversion).
    return tuple(answers[s][1] if answers[s][0] == 0 else 0 for s in subsets(ban))


def feasible(tips, full, ordered, ban):
    present = set(tips)
    for r in ordered:
        m, (a, b) = r
        if a in present and b in present and r not in ban:
            present.add(m)
    return full in present


def sample(e, ref, q, answers, current, old, rights, key, menu, detail):
    base = q.base
    rows = current | old.keys()
    ordered = sorted(menu)
    examples = set()
    checked = Counter()
    for b in sorted(rows):
        gap, n = answers[b]
        stable = "-"
        if b in old:
            stable = int(all(x*base[1] == y*ref for x, y in
                             zip(old[b], incidence(b, answers), strict=True)))
        if gap == "inf":
            check(not n and not feasible(e.tips, e.full, ordered, b), "feasible shadow")
            checked["inf"] += 1
        elif gap > 0:
            rest = menu.difference(b)
            check(price(e, rest)[:2] == (base[0]+gap, n), "literal ban price or count")
            checked["price"] += 1
            if (len(b), gap) not in examples:
                examples.add((len(b), gap))
                p, count, build, _ = distribution(e, rest)
                tree = build(0)
                check((p, count) == (base[0]+gap, n) and literal_tree(tree) <= rest
                      and e.score(tree) == p, "bad named replacement")
                detail["witnesses"].append([*key, encode(b), gap, n, p, tree.key.hex(),
                                            tags(proper(tree))])
        detail["labels"].append([*key, encode(b), len(b), len(set(b) & rights), int(b in old),
                                 int(b in current), gap, n, stable])
    return [checked["price"], checked["inf"], len(examples)]


def audit_menu(tool, e, labels, key, menu, rights, detail, start):
    summary = census(e, menu)
    p, n, factors, bans = summary
    current = set(bans)
    if start is None:
        old = dict.fromkeys(bans)
        ref = n
    else:
        ref, old = start
    queries = sorted({s for b in current | old.keys() for s in subsets(b)})
    answers, work = verify(tool, e, menu, summary, queries, labels)
    q = Avoid(e, menu)
    check(q.base == (p, n), "independent score drift")
    for b, value in answers.items():
        check(q.quote(b) == value, "full-profile repair disagrees with direct joins")
    if start is None:
        old = {b: incidence(b, answers) for b in bans}
        start = ref, old
    controls = sample(e, ref, q, answers, current, old, rights, key, menu, detail)
    detail["work"].append([*key, len(queries), *controls, q.pairs, *(work[k] for k in WORK.split())])
    stats = Counter()
    for root, group in chunks(factors):
        gaps = Counter(answers[b][0] for b in group)
        outcomes = set(answers[b] for b in group)
        stats.update(classes=1, responses=len(outcomes), mixed_gap=int(len(gaps)>1),
                     mixed_cost=int(len(set(gaps)-{"inf"}) > 1),
                     mixed_count=int(len(outcomes) > len(gaps)))
        detail["classes"].append([*key, f"{root:x}", len(group[0]), len(group),
                                  len(gaps), len(outcomes), signature(gaps)])
        for b in group:
            code = {2: "pair", 3: "triple"}.get(len(b), "wider")
            stats[code] += 1
            if answers[b][0] != "inf":
                stats["finite_"+code] += 1
                private = [answers[b[:i]+b[i+1:]][1] for i in range(len(b))]
                gap, alt = answers[b]
                detail["ties"].append([*key, encode(b), p, n, ",".join(map(str, private)),
                                       gap, alt, sum(private)+alt])
    counts = [sum(len(x) for _, x in f.classes.values()) for f in factors]
    stats.update(price=p, count=n, factors=len(counts), max_support=max((f.mass for f in factors), default=1),
                 max_optional=max(counts, default=0), optional=sum(counts),
                 pairs=sum(counts)*(sum(counts)-1)//2, within=sum(k*(k-1)//2 for k in counts))
    detail["menus"].append([*key, *(stats[f] for f in MENU.split())])
    return start, stats, {b: answers[b] for b in bans}


def historical(tool, e, labels, root, detail):
    dual = {(int(r["group"]), int(r["step"])): r for r in read(root/STUDY/"dual.tsv")}
    squares = {(int(r["group"]), int(r["step"])): r for r in read(root/STUDY/"squares.tsv")}
    finite = {}
    for g in range(10):
        path = paths(e, root/OLD, g)[1]["combined"]
        i, = [j for j, r in enumerate(path) if uncode(r.event["packet"])]
        rights = uncode(path[i].event["packet"])
        start = None
        for index, (step, menu) in enumerate(((0, path[i].menu), (1, path[i+1].before),
                                             ("stop", path[-1].menu))):
            start, c, curr = audit_menu(tool, e, labels, ("T25", g, 0, step),
                                        menu, rights, detail, start)
            d = dual.pop((g, index))
            s = squares.pop((g, index))
            check(int(d["price"]) == c["price"] and int(d["count"]) == c["count"] and
                  d["labelled"] == signature(Counter(map(len, curr))) and
                  c["finite_pair"] == int(s["costly"]) and
                  c["pair"] == int(s["blocker"]) and int(s["pairs"]) == c["pairs"],
                  "historical blocker comparison")
            finite[g, index] = {b: v for b, (v, _) in curr.items() if len(b) == 2 and v != "inf"}
        print("verified T25", g, flush=True)
    matched = {(g, b): tuple(finite[g, t][b] for t in range(3)) for g in range(10)
               for b in set.intersection(*(set(finite[g, t]) for t in range(3)))}
    for r in read(root/STUDY/"trajectories.tsv"):
        def decode(t):
            m, a, b = [int(x, 16) for x in t.split("/")]
            check(m == a | b and a < b, "bad named key")
            return m, (a, b)
        pair = tuple(sorted((decode(r["x"]), decode(r["y"]))))
        check(matched.pop((int(r["group"]), pair)) ==
              tuple(int(r[x]) for x in ("purchase", "grant", "stop")), "gap trajectory drift")
    check(not dual and not squares and not matched, "incomplete T25 check")


def prospective(tool, e, labels, temporal, frozen, detail):
    check(writepins(frozen, FILES) == (frozen/"freeze.sha256").read_text(), "altered forecast")
    heads = {(int(r["group"]), int(r["packet"])): r for r in read(frozen/"receivers.tsv")}
    predictions = defaultdict(dict)
    for r in read(frozen/"predictions.tsv"):
        b = tuple(sorted(uncode(r["ban"])))
        predictions[int(r["group"]), int(r["packet"])][b] = (r["gap"], int(r["n"]))
    for g in range(10):
        base, choices = opening(e, temporal, g)
        path = timeline(e, temporal, g)
        check(len(path)>=3 and path[0]["wave"] == 1, "short T26 path")
        for j, p in enumerate(choices):
            start = None
            menu = base | p
            head = heads.pop((g, j))
            check(p == uncode(head["rights"]), "changed offered splits")
            for h, row in enumerate(path):
                if h:
                    # Use all actual donor rules, even rights paid on the selected
                    # path that were absent in a counterfactual receiver.
                    menu |= literal_tree(row["donor"])
                check(menu == row["free"] | (path[0]["held"]-choices[0]) | p,
                      "counterfactual receiver reconstruction")
                for step in (0, 1, 2, "stop"):
                    if h != (len(path)-1 if step == "stop" else step):
                        continue
                    key = "selected" if j == 0 else "other", g, j, step
                    start, c, curr = audit_menu(tool, e, labels, key, menu, p, detail, start)
                    if j == 0:
                        check((c["price"], c["count"]) == (row["price"], row["count"]),
                              "T26 live price or winner count")
                    if not h:
                        check((c["price"], c["count"]) == (int(head["price"]), int(head["count"]))
                              and predictions.pop((g, j), {}) ==
                              {b: (str(gap), n) for b, (gap, n) in curr.items()},
                              "frozen T26 blocker drift")
        print("verified T26", g, flush=True)
    check(not heads and not predictions, "missing held packet")


def run(tool, root, temporal, out):
    e = Physical(root, "d10")
    labels = observations(e)
    detail = defaultdict(list)
    detail["literal"] = controls(tool)
    historical(tool, e, labels, root, detail)
    prospective(tool, e, labels, temporal, out/"frozen", detail)
    for name in HEADER:
        table(out/(name+".tsv"), HEADER[name], detail[name])


if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    for name in ("tool", "root", "temporal", "out"):
        cli.add_argument(name, type=Path)
    args = cli.parse_args()
    run(args.tool, args.root, args.temporal, args.out)
