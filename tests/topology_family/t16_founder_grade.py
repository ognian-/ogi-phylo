"""Audit forecasts against the sealed T16 paired scan and rescore decisions."""

import argparse
from collections import Counter, defaultdict
from pathlib import Path

from a15_founder import Experiment, check, parse, proper, table, tags
from a15_founder_native import read
from t16_founder_predict import check_lock, COSTS

HYBRID = "guarded_hybrid"
POLICY = "start lineage radius policy a b quote baseline prefix_key raw witness result oracle hit gain regret"
WORK = "extra_probes illegal joins reference"


def paid_match(root):
    check_lock(root)
    check((root / "actions.tsv").read_bytes() == (root / "paid/actions.tsv").read_bytes(),
          "preflight actions changed")
    by_start = defaultdict(dict)
    for x, y in zip(read(root / "paid/orders.tsv"), read(root / "orders.tsv"), strict=True):
        check(all(y[k] == v for k, v in x.items()), "preflight pair changed")
        if not y["after_ab"]:
            check(not y["prices"] and not y["best_ab"] and y["probes"] == y["illegal"] == "1", "illegal AB")
            continue
        key = int(y["a"]), int(y["b"])
        values = {i: int(v) for i, v in enumerate(y["prices"].split(",")) if v != "-"}
        check(not set(key) & values.keys() and int(y["illegal"]) == 22 - len(values)
              and int(y["reference"]) == len(values) + 1 and int(y["probes"]) == 23, "tail probe accounting")
        values[-1] = int(y["after_ab"])
        price = min(values.values())
        check(price == int(y["best_ab"]) and
              sorted(i for i, v in values.items() if v == price) == list(map(int, y["ties"].split(","))),
              "tail price or tie mismatch")
        by_start[y["start"]][key] = y
    return by_start


def category(start, acts, paid, triple, floor):
    """First failed eligibility test for each strict route. Keep all ties."""
    a, b, c = triple
    if not acts[b]["value"]:
        return "dormant-second", None
    if not acts[c]["value"]:
        return "dormant-third", None
    if (a, c) not in paid or (b, c) not in paid:
        return "missing-subpair", None
    ab, ac, bc = [int(paid[k]["after_ab"]) for k in ((a, b), (a, c), (b, c))]
    est = int(start["score"]) + ab + ac + bc - sum(int(acts[i]["value"]) for i in triple)
    if ab > floor + 1:
        return "outside-guard", est
    return ("predicted-strict" if est < floor else "unpredicted-strict"), est


def validate(e, tree, acts, pair, record, samples):
    """Independently execute the 22 paid tail probes, including every illegal one."""
    def edit(t, i):
        a = acts[i]
        return e.move(t, (int(a["cut"], 16), int(a["graft"], 16)))

    one = edit(tree, pair[0])
    before = e.work.copy()
    two = edit(one, pair[1])
    check(two.key.hex() == record["key"] and e.score(two) == int(record["after_ab"]), "prefix mismatch")
    before_tail = e.work.copy()
    price = int(record["after_ab"])
    best = two
    for i, value in enumerate(record["prices"].split(",")):
        if i in pair:
            continue
        third = edit(two, i)
        if third is None:
            check(value == "-", "missing scan")
            continue
        amount = e.score(third)
        check(amount == int(value), "tail price")
        if amount < price:
            price, best = amount, third
    check(best.key.hex() == record["winner"] and price == int(record["best_ab"]), "tail witness")
    samples[price].add(proper(best))
    exact = e.work - before
    check([exact[k] for k in ("probe", "illegal", "join", "reference")] ==
          [int(record[k]) for k in ("probes", "illegal", "joins", "reference")], "prefix work")
    return e.work - before_tail


def arm(name):
    kind = name.split("-", 1)[1]
    return "de-novo" if kind == "de-novo" else "natural" if kind == "natural" else "released"


def report(root, publish, e):
    paid = paid_match(root)
    starts = {s["start"]: s for s in read(root / "starts.tsv")}
    search = {s["start"]: s for s in read(root / "search.tsv")}
    costs = {s["start"]: s for s in read(root / "paid/cost.tsv")}
    actions, choices = defaultdict(list), defaultdict(dict)
    projections = defaultdict(dict)
    for r in read(root / "actions.tsv"):
        actions[r["start"]].append(r)
    for r in read(root / "decisions.tsv"):
        choices[r["start"]][r["policy"]] = r
    for r in read(root / "projection.tsv"):
        projections[r["start"]][r["policy"]] = r
    methods = list(next(iter(choices.values())))
    check(len(methods) == 17 and set(choices) == set(paid) == set(starts), "missing forecasts")
    policies, examples, routes = [], {}, []
    profiles, comparison = [], []
    samples = defaultdict(set)
    total = defaultdict(Counter)
    projection_stats = defaultdict(Counter)
    direct_comparison = defaultdict(Counter)
    for name, meta in starts.items():
        lineage, radius = meta["lineage"], meta["radius"]
        groups = ("all", arm(lineage), "stage-" + radius, "seed-" + lineage)
        t = e.read(parse(meta["clades"]))
        m = paid[name]
        acts = actions[name]
        floor = min(int(meta["score"]), *(int(x["value"]) for x in acts if x["value"]),
                    *(int(r["after_ab"]) for r in m.values()))
        best = min(floor, *(int(r["best_ab"]) for r in m.values()))
        check(best == int(search[name]["best"]) and int(search[name]["probes"]) == 1010 + 22 * len(m),
              "wrong paid total or exhaustive floor")
        check(int(costs[name]["probes"]) == 1010, "preflight charge")
        attempts = 0
        all_winning_classes = set()
        for (a, b), r in m.items():
            if int(r["best_ab"]) >= floor:
                continue
            for c, value in enumerate(r["prices"].split(",")):
                if value == "-" or int(value) >= floor:
                    continue
                code, estimate = category(meta, acts, m, (a, b, c), floor)
                attempts += 1
                optimal = int(value) == best
                routes.append([name, a, b, c, floor, r["after_ab"], estimate, value, best, code])
                if optimal:
                    all_winning_classes.add(code)
                    # Preserve a concrete optimal named witness for each
                    # access class and acquisition stratum, in ledger order.
                    example_key = arm(lineage), code
                    if example_key not in examples:
                        s = t
                        for z in (a, b, c):
                            s = e.move(s, (int(acts[z]["cut"], 16), int(acts[z]["graft"], 16)))
                        check(e.score(s) == best, "noncoherent example")
                        samples[best].add(proper(s))
                        examples[example_key] = [*example_key, name, a, b, c, floor, r["after_ab"], estimate,
                                                 best, s.key.hex(), tags(proper(s))]
        check(bool(attempts) == (best < floor), "strict route count")
        for mode, r in projections[name].items():
            stats = projection_stats[mode]
            stats["menus"] += 1
            if r["c"]:
                a, b, c = (int(r[k]) for k in ("a", "b", "c"))
                value = int(m[a, b]["prices"].split(",")[c])
                stats["available"] += 1
                stats["exact_estimate"] += int(value == int(r["estimate"]))
                if int(r["override"]):
                    stats["override"] += 1
                    stats["true"] += int(value < floor)
                    stats["false628"] += int(int(r["estimate"]) <= 628 < value)
                    stats["loss_single"] += min(floor, value) - best
                    stats["loss_full"] += min(floor, int(m[a, b]["best_ab"])) - best
            for k in COSTS:
                stats[k] += int(r[k])
        validated = {}

        def key(mode):
            return tuple(int(choices[name][mode][k]) for k in ("a", "b"))

        def outcome(mode):
            return min(floor, int(m[key(mode)]["best_ab"]))

        direct = m[key("direct")]
        for mode in methods:
            decision = choices[name][mode]
            pair = key(mode)
            record = m[pair]
            check(int(decision["floor"]) == floor and decision["key"] == record["key"]
                  and record["after_ab"] == decision["quote"], "decision mismatch")
            if pair not in validated:
                validated[pair] = validate(e, t, acts, pair, record, samples)
            charge = validated[pair]
            actual = outcome(mode)
            regret = actual - best
            raw = int(record["best_ab"])
            policies.append([name, lineage, radius, mode, *pair, decision["quote"], floor, record["key"], raw,
                             record["winner"], actual, best, int(actual < floor), floor - actual, regret,
                             *[charge[k] for k in ("probe", "illegal", "join", "reference")]])
            for group in groups:
                g = total[group, mode]
                g["starts"] += 1
                g["possible"] += int(best < floor)
                g["opportunity"] += floor - best
                g["hits"] += int(actual < floor)
                g["gain"] += floor - actual
                g["regret"] += regret
                g["strict_best"] += int(actual == best < floor)
                for k, column in (("probe", "probes"), ("illegal", "illegal"), ("join", "joins"),
                                  ("reference", "reference")):
                    g[column] += int(costs[name][column]) + charge[k]
            d = direct_comparison[mode]
            d["different"] += int(pair != key("direct"))
            d["first"] += int(pair[0] != key("direct")[0])
            d["informative"] += int(pair != key("direct") and best < floor)
            d["prefix_tree"] += int(record["key"] != direct["key"])
            d["witness"] += int(record["winner"] != direct["winner"])
            d["raw_price"] += int(raw != int(direct["best_ab"]))
            d["win"] += int(actual < outcome("direct"))
            d["loss"] += int(actual > outcome("direct"))
        profiles.append([name, floor, best, len(m), attempts, ",".join(sorted(all_winning_classes)) or "-",
                         *[outcome(m) for m in methods]])
        if key(HYBRID) != key("direct") or best < floor:
            comparison.append([name, floor, best, *key("direct"), direct["best_ab"], outcome("direct"),
                               *key(HYBRID), m[key(HYBRID)]["best_ab"], outcome(HYBRID),
                               projections[name]["guarded"]["estimate"]])
    e.verify(samples)
    table(root / "selected.tsv", POLICY + " " + WORK, policies)
    table(root / "strict.tsv", "start a b c floor quote estimate actual oracle class", routes)
    table(root / "route-witnesses.tsv", "stratum class start a b c floor quote estimate actual key clades",
          examples.values())
    table(root / "audit-work.tsv", "metric count", sorted(e.work.items()))

    def aggregate(stem, group, heading, records):
        table(publish / ("t16-founders-" + stem + ".tsv"), group + " " + heading,
              [[*ids, *(values[k] for k in heading.split())] for ids, values in records])

    aggregate("policies", "stratum method", "starts possible opportunity hits strict_best gain regret probes "
              "illegal joins reference", ((k, v) for k, v in total.items() if not k[0].startswith("seed-")))
    aggregate("lineages", "lineage method", "starts possible opportunity hits strict_best gain regret",
              (((g[5:], m), v) for (g, m), v in total.items() if g.startswith("seed-") and
               m in ("price", "direct", "incidence", "cycles", HYBRID)))
    aggregate("differences", "method", "different first informative prefix_tree witness raw_price win loss",
              (((k,), v) for k, v in direct_comparison.items()))
    aggregate("projections", "method", "menus available exact_estimate override true false628 loss_single "
              "loss_full " + " ".join(COSTS), (((k,), v) for k, v in projection_stats.items()))
    table(publish / "t16-founders-cases.tsv", "start floor best legal strict_triples classes " + " ".join(methods),
          profiles)
    table(publish / "t16-founders-disagreements.tsv", "start floor best direct_a direct_b direct_raw direct_result "
          "hybrid_a hybrid_b hybrid_raw hybrid_result estimate", comparison)
    table(publish / "t16-founders-examples.tsv", "stratum class start a b c floor quote estimate actual key",
          (r[:-1] for r in examples.values()))


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("source", type=Path)
    p.add_argument("out", type=Path)
    p.add_argument("publish", type=Path)
    args = p.parse_args()
    args.publish.mkdir(exist_ok=True, parents=True)
    report(args.out, args.publish, Experiment(args.source))
