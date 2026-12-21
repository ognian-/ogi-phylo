"""Audit ordered neutral contacts, continuation regret and native controls.

python3 -B tests/topology_family/a15_founder_report.py RESULTS_ROOT WORK PUBLICATION
"""

from argparse import ArgumentParser
from collections import Counter, defaultdict
from itertools import combinations
from pathlib import Path

from a15_founder import Experiment, check, parse, proper, table
from a15_founder_native import read, tbr


def pack(values):
    return ",".join(map(str, sorted(values))) or "-"


def controls(out, publish):
    rows = []
    for panel in ("control", "fresh"):
        for temp in ("warm", "cold"):
            for arm in ("untouched", "inside", "outside"):
                group = [r for r in read(out / "a4.tsv") if r["panel"] == panel and r["case"] == temp and
                         ("untouched" if r["mode"] in ("natural", "original") else
                          "inside" if r["box"] == "42" else "outside") == arm]
                rows.append([panel, temp, arm, len(group), len({r["input"] for r in group}),
                             sum(r["eight"] == "8" for r in group), sum(r["after"] == "629" for r in group),
                             sum(r["after"] == "628" for r in group), sum(r["end_box"] == "42" for r in group),
                             sum(int(r["work"]) + int(r["audit"]) for r in group)])
    table(publish / "d10-founder-a4.tsv", "panel source released runs unique_bytes all_eight hit629 hit628 "
          "end42 work_with_audit", rows)
    d = {r["start"]: r for r in read(out / "direct.tsv")}
    direct = defaultdict(list)
    for r in read(out / "direct-paths.tsv"):
        direct[r["start"]].append(r)
    paid = defaultdict(list)
    for r in read(out / "paid.tsv"):
        paid[r["start"]].append(r)
    native = []
    for name in sorted(paid):
        path = paid[name]
        x = d[name]
        check(x["input"] == path[0]["input"], "unmatched start")
        hits = [int(y["work"]) for y in direct[name] if y["score"] == "629"]
        scans = [int(y["cumulative"]) for y in path if y["after"] == "629"]
        native.append([name, x["after"], x["end_box"], int(x["work"]) + int(x["audit"]),
                       min(hits) if hits else None, path[-1]["after"], path[-1]["end_box"], len(path),
                       path[-1]["cumulative"], 0 if x["before"] == "629" else min(scans) if scans else None,
                       sum(int(y["both"]) for y in path)])
    table(publish / "d10-founder-native.tsv", "start single end_box single_work first629 tbr tbr_end_box "
          "scans tbr_work tbr_first629 two_ended", native)


def prices(row, active=24):
    choices = {-1: int(row["after_ab"])}
    for k, s in enumerate(row["prices"].split(",")[:active]):
        if s != "-":
            choices[k] = int(s)
    return choices


def conflict(e, source, out, meta, acts, pair, rev, x, y):
    """Two legal orders, identical immediate price and no common best action."""
    name = pair["start"]
    both = x.keys() & y.keys()
    regret, action = min((max(x[z] - min(x.values()), y[z] - min(y.values())), z) for z in both)
    check(regret > 0, "missing strict regret")
    q = min(parse(pair["added"]) ^ parse(rev["added"]) | parse(pair["removed"]) ^ parse(rev["removed"]),
            key=lambda m: (m.bit_count(), m))
    initial = e.read(parse(meta[name]["clades"]))
    records = []
    verify = defaultdict(set)
    for r, values in ((pair, x), (rev, y)):
        case = f"{name}-{r['a']}-{r['b']}"
        folder = out / "conflicts" / case
        folder.mkdir(parents=True, exist_ok=True)

        def move(t, z):
            act = acts[name][int(z)]
            return e.move(t, (int(act["cut"], 16), int(act["graft"], 16)))

        t = move(move(initial, r["a"]), r["b"])
        check(t.key.hex() == r["key"] and e.score(t) == int(r["after_ab"]), "conflict replay")
        verify[int(r["after_ab"])].add(proper(t))
        for z, cost in values.items():
            s = t if z == -1 else move(t, z)
            check(e.score(s) == cost, "tail price")
            verify[cost].add(proper(s))
        e.export(t, folder / "start.pb")
        exe = source / "atg-reversals.kWiz1OWq/release/final/bin/larch3"
        scans = list(tbr(e, exe, folder / "start.pb", folder, case))
        records.append([name, r["a"], r["b"], r["after_a"], r["after_b"], r["after_ab"], r["box"],
                        r["eight"], r["best_ab"], r["ties"], regret, action, f"{q:x}", int(q in proper(t)),
                        scans[0][5], scans[-1][5], len(scans), scans[-1][11]])
    e.verify(verify)
    check(records[0][13] != records[1][13], "question fails")
    return records


def report(source, out, publish):
    e = Experiment(source)
    e.memo = {}
    counts = defaultdict(Counter)
    paired = []
    policies = []
    meta = {r["start"]: r for r in read(out / "starts.tsv")}
    summary = {r["start"]: r for r in read(out / "search.tsv")}
    acts = defaultdict(dict)
    orders = defaultdict(dict)
    for r in read(out / "actions.tsv"):
        acts[r["start"]][int(r["id"])] = r
    for r in read(out / "orders.tsv"):
        orders[r["start"]][int(r["a"]), int(r["b"])] = r
    for name, actions in acts.items():
        score = int(meta[name]["score"])
        summary_row = summary[name]
        p = orders[name]
        check(len(p) == 414 and len(actions) == 24, "incomplete menu")
        base = {i: int(r["value"]) for i, r in actions.items() if r["value"]}
        for (i, j), r in p.items():
            if not r["after_ab"]:
                continue
            values = prices(r)
            check(min(values.values()) == int(r["best_ab"]) and
                  pack(k for k in values if values[k] == min(values.values())) == r["ties"], "tie loss")
            if j not in base:
                counts["all"]["new_second"] += 1
            if min(values.values()) < min(prices(r, 18).values()):
                counts["all"]["new_third_gain"] += 1
            if min(values.values()) < int(r["after_ab"]):
                optimal = [z for z in values if values[z] == min(values.values())]
                region = int(actions[i]["parent"], 16) | int(actions[j]["parent"], 16)
                if any(not region & int(actions[z]["parent"], 16) for z in optimal):
                    counts["all"]["distant_best"] += 1
            for z, v in values.items():
                if z in base and j in base and min(base[i], base[j], base[z]) >= score and v < score:
                    counts["all"]["three_nonimprovers_gain"] += 1
        for i, j in combinations(sorted(base), 2):
            ab, ba = p[i, j], p[j, i]
            neutral = base[i] == base[j] == score

            def note(key):
                counts["all"][key] += 1
                if neutral:
                    counts["neutral"][key] += 1

            note("pairs")
            if not ab["key"] or not ba["key"]:
                note("one_legal" if bool(ab["key"]) != bool(ba["key"]) else "both_illegal")
                continue
            x, y = prices(ab), prices(ba)
            if ab["key"] == ba["key"]:
                check(x == y and ab["added"] == ba["added"] and ab["removed"] == ba["removed"],
                      "same endpoint has different continuation")
                note("commute")
                mixed = score - base[i] - base[j] + int(ab["after_ab"])
                if mixed:
                    note("mixed_negative" if mixed < 0 else "mixed_positive")
                    if int(ab["after_ab"]) < min(score, base[i], base[j]):
                        note("joint_better")
                continue
            note("different")
            if x.keys() != y.keys():
                note("rights")
            if x != y:
                note("vector")
            if x[-1] != y[-1]:
                note("immediate")
            if min(x.values()) != min(y.values()):
                note("downstream")
                if x[-1] == y[-1]:
                    note("hidden_value")
            if set(ab["ties"].split(",")).isdisjoint(ba["ties"].split(",")):
                note("no_common")
                if x[-1] == y[-1]:
                    note("hidden_choice")
                    paired.extend(conflict(e, source, out, meta, acts, ab, ba, x, y))

        def greedy(i):
            options = {j: int(p[i, j]["after_ab"]) for j in actions if i != j and p[i, j]["after_ab"]}
            j = min(options, key=lambda a: (options[a], a))
            return min(base[i], int(p[i, j]["best_ab"])) if options[j] <= base[i] else base[i]

        first = min(base, key=lambda z: (base[z], z))
        rand = next(z for z in sorted(base) if base[z] == score)
        best = min(int(r["best_ab"]) for r in p.values() if r["best_ab"])
        oracle = min(best, score, min(base.values()))
        check(oracle == int(summary_row["best"]), "incorrect continuation")
        active = min(score, min(base.values()), min(min(prices(r, 18).values()) for (i, j), r in p.items()
                                                  if r["after_ab"] and j in base))
        policies.append([name, score, min(base.values()), greedy(first), greedy(rand), active, oracle,
                         summary_row["ties"]] + [summary_row[k] for k in ("probes", "illegal", "joins",
                                                                          "reference", "verified")])
    table(publish / "d10-founder-orders.tsv", "panel metric count",
          [[k, m, v] for k in counts for m, v in sorted(counts[k].items())])
    table(publish / "d10-founder-conflicts.tsv", "start a b a_score b_score pair box eight best actions regret "
          "minimax clade present tbr_first tbr_end scans work", paired)
    table(publish / "d10-founder-menus.tsv", "start score single greedy neutral active exhaustive ties probes "
          "illegal joins reference verified", policies)
    table(out / "conflict-cost.tsv", "type count", sorted(e.work.items()))


if __name__ == "__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("source", type=Path)
    p.add_argument("out", type=Path)
    p.add_argument("publication", type=Path)
    args = p.parse_args()
    args.publication.mkdir(exist_ok=True, parents=True)
    controls(args.out, args.publication)
    report(args.source, args.out, args.publication)
