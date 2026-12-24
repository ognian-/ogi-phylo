"""Audit U29 receipts, frozen histories, rollback and separate conditional endpoints."""
from argparse import ArgumentParser
from collections import Counter, defaultdict
from pathlib import Path

from campaign import table
from optimal import check
from u29_exchange import rows
from u29_pilot import LIMITS, POLICIES, KEY, PAIRS
from u29_walk import ACTIONS, QUOTA, Reading


def ints(row, keys):
    return tuple(int(row[k]) for k in keys.split())


def reading(row, prefix=""):
    return Reading(*(int(row[prefix+k]) for k in KEY.split()))


def valid(y, panel):
    check(y.lower <= int(panel["best"]) <= y.score and 0 <= y.strict <= y.upper <= 135135 and
          1 <= y.known <= y.upper and y.upper >= int(panel["optima"]) and
          (y.score > int(panel["best"]) or y.known <= int(panel["optima"])) and
          (y.strict == 0) == (y.score == y.lower), "bad conditional score or count")


def audit(panel, policy, actions, endpoints, debit, learn):
    y = Reading(int(panel["score"]), int(panel["lower"]),
                135135 if panel["score"] != panel["lower"] else 0, 135135, 1)
    check(len(actions) == LIMITS[-1], "action length")
    calls, bill = Counter(), Counter()
    work = rolled = noop = 0
    trace = [(0, 0, y)]
    costs = "physical proof chart verify"
    versions = (0, 0)
    for i, row in enumerate(actions):
        k, slot = row["action"], i+1
        check(slot == int(row["slot"]) and len(k) == 1 and k in ACTIONS, "nonsequential action")
        if i % 12 < 6 or policy in ("independent", "round"):
            check(k == ACTIONS[i % 3], "missed mandatory action")
        old, new = reading(row, "before_"), reading(row)
        valid(new, panel)
        paid, estimate, gain, keep = ints(row, "work estimate gain retained")
        physical, proof, chart, verify = ints(row, costs)
        check(min(physical, proof, chart, verify) >= 0 and estimate in (0, QUOTA)
              and physical % 8 == proof % 8 == 0 and verify in (0, 8)
              and (k == "P" or not physical) and (k == "B" or not proof)
              and (k == "G" or not chart+verify), "foreign charge")
        check(0 <= paid <= estimate <= QUOTA and paid == sum(ints(row, costs)) and
              old.gain(new) == gain and new.lower >= old.lower and new.score <= old.score and
              new.upper <= old.upper and keep in (0, 1), "invalid change or debit")
        ver = ints(row, "proof_version grammar_version")
        calls[k] += 1
        bill.update({f: int(row[f]) for f in costs.split()})
        work += paid
        rolled += (1-keep)*paid
        noop += paid == 0
        if policy == "lookahead" and i % 12 >= 6:
            j = i % 6
            if j == 0:
                paths = []
            route = PAIRS[j//2]
            check(row["trial"] == route and k == route[j % 2], "unpriced route")
            if j % 2 == 0:
                check(old == y, "leaked trial")
                middle = new, keep
            else:
                check(middle == (old, keep), "broken continuation")
                paths.append((new, keep, ver))
            if j != 5:
                continue
            best = max(range(3), key=lambda h: paths[h][0].order())
            check([p[1] for p in paths] == [int(a == best) for a in range(3)], "wrong rollback")
            y, _, ver = paths[best]
        else:
            check(old == y and keep and row["trial"] == "-", "broken committed state")
            y = new
        check(all(a <= b for a, b in zip(versions, ver, strict=True)), "returned stale version")
        if row["trial"] == "-":
            check((ver[0] > versions[0]) == bool(proof) and ver[1] == versions[1]+int(bool(verify)),
                  "unpaid version")
        versions = ver
        trace.append((work, slot, y))
        if panel["dev"] == "1":
            learn[min(2, old.score-old.lower), k].update(calls=1, gain=gain, work=paid)
        if slot in LIMITS:
            end = endpoints[slot]
            check(ints(end, "work rolled noop reserved") == (work, rolled, noop, slot*QUOTA)
                  and ints(end, "P B G") == tuple(calls[z] for z in ACTIONS)
                  and reading(end) == y and all(int(end[k]) == bill[k] for k in costs.split())
                  and versions == ints(end, "proof_version version"), "wrong checkpoint")
            if panel["dev"] == "0":
                cap = int(debit[slot]["common"])
                point = max((x for x in trace if x[0] <= cap), key=lambda x: x[:2])
                check((*ints(debit[slot], "work calls"), reading(debit[slot])) == point, "wrong cost cap")


def damage(panel, actions, ends, debits):
    for index, key in ((0, "work"), (2, "upper"), (6, "retained"), (7, "before_score"),
                       (11, "trial"), (13, "slot"), (17, "gain")):
        bad = [r.copy() for r in actions]
        bad[index][key] = "wrong" if key == "trial" else str(int(bad[index][key])+1)
        try:
            audit(panel, "lookahead", bad, ends, debits, {})
        except AssertionError:
            continue
        raise AssertionError("altered trial accepted")


def summarize(pilot):
    windows = {r["region"]: r for r in rows(pilot/"u29-windows.tsv")}
    check(len(windows) == 40 and sum(int(r["dev"]) for r in windows.values()) == 16, "holdout")
    jobs = {(name, p) for name, r in windows.items()
            for p in (("round",) if int(r["dev"]) else POLICIES)}
    actions, ends, debits = defaultdict(list), defaultdict(dict), defaultdict(dict)
    for r in rows(pilot/"actions.tsv"):
        actions[r["region"], r["policy"]].append(r)
    for target, path, key in ((ends, "endpoints", "calls"), (debits, "debit", "budget")):
        for r in rows(pilot/f"u29-{path}.tsv"):
            group = target[r["region"], r["policy"]]
            check(int(r[key]) not in group, "duplicate endpoint")
            group[int(r[key])] = r
    check(actions.keys() == jobs == ends.keys() and len(debits) == 120, "policy panel")
    learn = defaultdict(Counter)
    for name, p in sorted(jobs):
        k = name, p
        r = windows[name]
        audit(r, p, actions[k], ends[k], debits.get(k), learn)
        if p == "lookahead":
            damage(r, actions[k], ends[k], debits[k])
    history = rows(pilot/"u29-history.tsv")
    check(len(history) == len(learn) == 9, "missing pretraining action")
    for r in history:
        d = learn[int(r["gap"]), r["action"]]
        check(ints(r, "calls work gain rate") == (d["calls"], d["work"], d["gain"],
              d["gain"]*QUOTA//max(1, d["work"])), "future history")

    labels = [r for r in windows if windows[r]["dev"] == "0"]
    for s in LIMITS:
        for name in labels:
            common = min(int(ends[name, p][s]["work"]) for p in POLICIES)
            check(all(int(debits[name, p][s]["common"]) == common for p in POLICIES), "common work")
    for mode, source in (("quota", ends), ("debit", debits)):
        for slot in LIMITS:
            for p in POLICIES:
                tally = Counter()
                for name in labels:
                    z = source[name, p][slot]
                    r = windows[name]
                    best, optima = ints(r, "best optima")
                    y = reading(z)
                    tally.update(work=int(z["work"]), reached=y.score == best, gap=y.score-best,
                                 score_proved=y.lower == y.score, lb_gap=best-y.lower,
                                 strict=y.strict, upper_excess=y.upper-optima, count_proved=y.known == y.upper,
                                 all_found=y.score == best and y.known == optima,
                                 missing=optima-(y.known if y.score == best else 0),
                                 rolled=int(z.get("rolled", 0)))
                yield (mode, slot, p, len(labels), *(tally[k] for k in SUMMARY.split()[4:-1]),
                       tally["rolled"] if mode == "quota" else "-")


SUMMARY = ("budget nominal_calls policy regions work reached gap score_proved lb_gap strict upper_excess missing "
           "all_found count_proved rolled")


def branches(pilot):
    items = {(r["region"], s): {} for r in rows(pilot/"u29-windows.tsv") if r["dev"] == "0" for s in LIMITS}
    for r in rows(pilot/"u29-branches.tsv"):
        key = r["region"], int(r["calls"])
        check(key in items and r["route"] in PAIRS and r["route"] not in items[key], "foreign continuation")
        items[key][r["route"]] = r
    check(len(items) == 72, "missing forecast")
    for s in LIMITS:
        tally = Counter()
        for (region, slot), offers in items.items():
            if slot != s:
                continue
            check(offers.keys() == set(PAIRS), "missing route")
            keys = {k: reading(r).order() for k, r in offers.items()}
            truth = {k for k in offers if keys[k] == max(keys.values())}
            check(truth == {k for k, r in offers.items() if int(r["best"])}, "wrong best")
            tally["decisions"] += 1
            tally["work"] += sum(int(r["work"]) for r in offers.values())
            tally["informative"] += len(truth) < len(offers)
            for k in (*PAIRS, "greedy", "history"):
                pick, = [a for a, r in offers.items() if a == k or int(r.get(k, 0))]
                tally[k] += pick in truth
        yield (s, tally["decisions"], tally["informative"], tally["work"],
               *(tally[k] for k in (*PAIRS, "greedy", "history")))


def transfer(w):
    ts = rows(w/"transfer/u29-transfer.tsv")
    trial = rows(w/"return/u29-returns.tsv")
    loops = rows(w/"feedback/u29-feedback.tsv")
    check(len(ts) == 45 and len(trial) == 15 and len(loops) == 180, "transfer panel")
    groups = {(r["rank"], r["bank"]): int(r["old_violations"]) for r in trial}
    check(len(groups) == 15 and sum(v == 0 for v in groups.values()) == 1, "overstated open points")
    champions = {}
    for z in ts:
        k = z["rank"], z["bank"]
        check(int(z["old_violations"]) == groups[k] and int(z["score"]) <= int(z["projected"])
              and int(z["hit"]) <= int(z["tight"]), "projection discrepancy")
        if z["arm"] == "signed":
            champions[k] = int(z["score"])
        if z["arm"] == "choice":
            check(z["hit"] == z["tight"], "omitted alternative")
    for arm in ("distance", "packing", "integer"):
        items = defaultdict(list)
        for z in loops:
            if z["arm"] == arm:
                items[z["rank"], z["bank"]].append(z)
        check(items.keys() == groups.keys(), "missing feedback")
        values = Counter()
        for k, run in items.items():
            v = champions[k]
            for j, z in enumerate(run, 1):
                check(int(z["epoch"]) == j and int(z["start"]) == v >= int(z["direct"]) >= int(z["score"])
                      and int(z["probes"]) == 96 and int(z["winners"]) >= 1, "invalid feedback")
                values["gain_chart"] += int(z["direct"])-int(z["score"])
                values["chart"] += int(z["chart_work"])
                values["probes"] += 96
                values["profiles"] += int(z["profiles"])
                values["joins"] += int(z["joins"])
                v = int(z["score"])
            values["improved"] += v < champions[k]
            values["gain"] += champions[k]-v
            values["multiple"] += int(z["winners"]) > 1
            if groups[k] == 0:
                values["open_score"] = v
                values["open_count"] = int(z["winners"])
        yield (arm, *(values[k] for k in FEEDBACK.split()[1:]))


FEEDBACK = "arm probes profiles joins chart improved gain gain_chart multiple open_score open_count"


def main(run, out):
    pilot = run/"pilot"
    table(out/"u29-policy.tsv", SUMMARY, summarize(pilot))
    table(out/"u29-forecast.tsv", "calls decisions informative work PG BP GB greedy history", branches(pilot))
    table(out/"u29-exchange.tsv", FEEDBACK, transfer(run))


if __name__ == "__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("run", type=Path)
    p.add_argument("out", type=Path)
    args = p.parse_args()
    main(args.run, args.out)
