"""Reconstruct resource prefixes from paid transactions. Timers never steer."""
from argparse import ArgumentParser
from bisect import bisect_right
from collections import Counter, defaultdict
from dataclasses import astuple
from fractions import Fraction
from pathlib import Path

from campaign import table
from optimal import check
from u29_walk import ACTIONS, Reading
from u30_run import CHARGES, POLICIES, STATUS, TURNS, decide, rates, rows

CAPS = {"calls": (12, 36, 108), "work": (6, 18, 54),
        "cpu": (100, 500, 2000), "wall": (100, 500, 2000)}
COST = "calls work P B G idleP unpaid censored"
QUALITY = "reached gap score_proved lb_gap strict upper_excess missing recovered count_proved"
HEAD = "mode limit policy"
POINT = ("region "+HEAD+" cap used next "+COST+" "+STATUS+
         " chart_score chart_count optimal optima champion")
SUMMARY = HEAD+" regions "+COST+" "+QUALITY
PAIRED = "mode limit comparator better equal worse more_recovered less_recovered more_proved less_proved"


def check_turns(r, policy, turns, times, learned):
    check(len(turns) == len(times) == TURNS, "missing transactions")
    quota, width, total = map(int, (r["quota"], r["size"], r["total"]))
    check(quota == width << (width-1), "different reservation")
    now = Reading(int(r["score"]), int(r["lower"]), total if r["lower"] != r["score"] else 0, total, 1)
    readings = [now]
    counter = Counter()
    costs = [counter.copy()]
    meters = {k: [0] for k in CAPS}
    last, seen, empty, prior, versions = {}, Counter(), None, None, (0, 0)
    for i, (a, t) in enumerate(zip(turns, times, strict=True), 1):
        check(all((row["region"], row["policy"], int(row["slot"])) == (r["region"], policy, i)
                  for row in (a, t)), "misplaced event")
        check(prior is None or prior == a["parent"], "disconnected proposal")
        check(len(a["commit"]) == len(a["parent"]) == 64 and a["commit"] != a["parent"], "state ID")
        prior = a["commit"]
        op, cost = a["action"], int(a["work"])
        bill = {k: int(a[k]) for k in CHARGES}
        legal = {"P": {"physical"}, "B": {"proof"}, "G": {"chart", "verify"}}
        check(op in legal and all(v >= 0 and (k in legal[op] or not v) for k, v in bill.items())
              and 0 <= cost == sum(bill.values()) <= quota, "debit")
        check(all(bill[k] % width == 0 for k in ("physical", "proof", "verify")), "fractional join")
        idle = int(versions == empty)
        check(idle == int(a["idle"]), "stale idle bit")
        gap = min(2, now.score-now.lower)
        rate = {k: learned[gap, k] if policy == "history" else last.get(k, 0) for k in ACTIONS}
        check(all(rate[k] == Fraction(a["rate_"+k]) for k in ACTIONS), "contaminated rate")
        # A proof queue can be exhausted even at equality. Its eligibility
        # is re-evaluated from the actual domains on deep replay.
        allowed = []
        for proof in (True, False) if now.lower == now.score else (True,):
            def rank(k):
                return k != "B" or proof, rate[k], -counter[k], -seen[k]
            allowed.append(decide(policy, i, idle, rank))
        check((a["preferred"], op) in allowed, "out-of-policy action")
        if op == "P":
            check(not idle or not cost, "stale empty action")
            empty = None if cost else versions
        new = int(a["frontier"]), int(a["version"])
        check((new[0] > versions[0] if bill["proof"] else new[0] == versions[0]) and
              new[1] == versions[1]+int(bool(bill["verify"])) and bill["verify"] in (0, width),
              "unfunded installation")
        versions = new
        after = Reading(*(int(a[k]) for k in STATUS.split()))
        gain = now.gain(after)
        check(gain == int(a["gain"]) and now.lower <= after.lower <= after.score <= now.score and
              0 <= after.strict <= after.upper <= now.upper and 0 < after.known <= after.upper and
              (after.strict == 0) == (after.score == after.lower), "illegal transition")
        check(after.score != now.score or after.known >= now.known, "lost tie")
        last[op], seen[op] = Fraction(gain, max(1, cost)), i
        counter.update([op])
        counter.update(calls=1, work=cost, idleP=int(op == "P" and not cost))
        check(counter["work"] == int(a["spent"]), "lost payment")
        costs.append(counter.copy())
        now = after
        readings.append(now)
        meters["calls"].append(i)
        meters["work"].append(counter["work"])
        for m in ("cpu", "wall"):
            v = int(t[m+"_ns"])
            check(v > meters[m][-1], "reversed clock")
            meters[m].append(v)
    return meters, costs, readings


def report(src, out):
    inputs = rows(src/"inputs.tsv")
    learned = rates()
    oracle = {a["region"]: a for a in rows(src/"u30-oracle.tsv")}
    check(len(oracle) == len(inputs) == 24, "wrong panel")
    totals, pairings = defaultdict(Counter), defaultdict(dict)
    points = defaultdict(list)
    events, clocks = defaultdict(list), defaultdict(list)
    for k, pool in (("turns", events), ("timing", clocks)):
        for a in rows(src/(k+".tsv")):
            pool[a["region"], a["policy"]].append(a)
    for r in inputs:
        name = r["region"]
        best, count = (int(oracle[name][k]) for k in ("best", "optima"))
        for policy in POLICIES:
            turns, times = events.pop((name, policy)), clocks.pop((name, policy))
            meters, costs, readings = check_turns(r, policy, turns, times, learned)
            for mode, limits in CAPS.items():
                observations = mode in ("cpu", "wall")
                values = meters[mode]
                unit = 1000000 if observations else int(r["quota"]) if mode == "work" else 1
                for limit in limits:
                    cap = limit*unit
                    index = bisect_right(values, cap)-1
                    x = readings[index]
                    stats = costs[index].copy()
                    witness = r["tree"]
                    price, size = int(r["score"]), 1
                    if index:
                        z = turns[index-1]
                        stats["unpaid"] = int(z["pending"] != "-")
                        witness = z["champion"]
                        price, size = int(z["chart_score"]), int(z["count"])
                    stats["censored"] = int(index == TURNS)
                    missing = count-(x.known if x.score == best else 0)
                    certified = x.score == x.lower and x.upper == x.known
                    check(x.lower <= best <= x.score and x.upper >= count and missing >= 0
                          and (not certified or not missing), "bad prefix")
                    stats.update(regions=1, reached=int(x.score == best), gap=x.score-best,
                                 score_proved=int(x.lower == x.score), lb_gap=best-x.lower,
                                 strict=x.strict, upper_excess=x.upper-count, missing=missing,
                                 recovered=int(not missing), count_proved=int(certified))
                    totals[mode, limit, policy].update(stats)
                    pairings[mode, limit, name][policy] = x.order(), int(not missing), int(certified)
                    following = values[index+1]-values[index] if index < TURNS else "-"
                    points[observations].append((name, mode, limit, policy, cap, values[index], following,
                                                 *(stats[k] for k in COST.split()), *astuple(x),
                                                 price, size, best, count, witness))
    check(not events and not clocks, "unused trajectory")
    for timed in (False, True):
        summary, paired = [], []
        for mode, limits in CAPS.items():
            if (mode in ("cpu", "wall")) != timed:
                continue
            for limit in limits:
                for p in POLICIES:
                    c = totals[mode, limit, p]
                    summary.append((mode, limit, p, *(c[k] for k in SUMMARY.split()[3:])))
                    if p == "bp":
                        continue
                    v = Counter()
                    for r in inputs:
                        obs = pairings[mode, limit, r["region"]]
                        for i, (x, y) in enumerate(zip(obs["bp"], obs[p], strict=True)):
                            v[i, (x > y)-(x < y)] += 1
                    paired.append((mode, limit, p, v[0, 1], v[0, 0], v[0, -1],
                                   v[1, 1], v[1, -1], v[2, 1], v[2, -1]))
        prefix = "clock-" if timed else "u30-"
        table(out/(prefix+"points.tsv"), POINT, points[timed])
        table(out/(prefix+"summary.tsv"), SUMMARY, summary)
        table(out/(prefix+"paired.tsv"), PAIRED, paired)


if __name__ == "__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("src", type=Path)
    p.add_argument("out", type=Path)
    a = p.parse_args()
    report(a.src, a.out)
