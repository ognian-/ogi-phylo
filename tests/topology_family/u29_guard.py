"""Retrospective U29 tests for exact rates and repeat suppression.

Leave the pilot untouched. Replay each schedule after fixing all trajectories
for a region. Validate both the reserved and common-debit checkpoints.
"""

from argparse import ArgumentParser
from collections import Counter, defaultdict
from dataclasses import astuple, dataclass
from fractions import Fraction
from hashlib import sha256
from itertools import product
from pathlib import Path
import csv
import resource
import time

from campaign import table
from optimal import check
from u29_oracle import Oracle, Universe
from u29_pilot import LIMITS, POLICIES
from u29_region import DEV, encode, regions
from u29_walk import ACTIONS, QUOTA, Reading, Walk


PINS = {
    "actions.tsv": "f86856b82f73a42387764e44f639690985009c3bbf517f3b2736d0a07f2eb486",
    "u29-history.tsv": "d39155b4163c7452344c7ed7b2437d306cd2fffb47eccd1bf37d05f31da796ba",
    "u29-windows.tsv": "e42ded2b32474f6d3327ad476f62b7665bbf17e7ead31b5f1d43698903ac4e63",
    "u29-endpoints.tsv": "14aaa92edf80243df4f6df88d37c006e3219f297676380999e8a521769033f22",
    "u29-debit.tsv": "17cb1943fffa63bebbfe4283b06ee9027de60b52e1900b04013f36d00b26cdbf",
}
ARMS = tuple(product(("greedy", "history"), ("floor", "exact"), (0, 1)))
BILL = "physical proof chart verify".split()
KEYS = "score lower strict upper known"
CONFIG = "policy rate guard"
COUNT = ("calls work P B G physical proof chart verify noop flex_noop flex_idle redirected")
ACTION = ("region "+CONFIG+" slot flexible proof_version chart_version idle estimate_P estimate_B estimate_G "
          "rate_P rate_B rate_G preferred action physical proof chart verify work spent gain "+KEYS)
POINT = ("region "+CONFIG+" mode limit cap "+COUNT+" "+KEYS+" optimum optima witness")
METRICS = "reached gap score_proved lb_gap strict upper_excess missing all_found count_proved"
SUMMARY = "mode limit "+CONFIG+" regions cap "+COUNT+" "+METRICS


def rows(pilot, name):
    path = pilot/name
    check(sha256(path.read_bytes()).hexdigest() == PINS[name], "pilot input drift " + name)
    with path.open() as stream:
        return list(csv.DictReader(stream, delimiter="\t"))


def inputs(pilot):
    windows = {r["region"]: r for r in rows(pilot, "u29-windows.tsv")}
    check(DEV == {"d5", "d7", "d8", "d9"} and len(windows) == 40, "different holdout")
    develop = {name for name, row in windows.items() if row["case"] in DEV}
    held = windows.keys()-develop
    check(len(held) == 24 and len(develop) == 16, "holdout size")
    # Freeze all nine rates using only the mandatory round policy on development cases.
    history = defaultdict(Counter)
    paired = defaultdict(list)
    for r in rows(pilot, "actions.tsv"):
        name, policy, k = r["region"], r["policy"], r["action"]
        if name in develop:
            check(policy == "round", "training contamination")
            gap = min(2, int(r["before_score"])-int(r["before_lower"]))
            history[gap, k].update(gain=int(r["gain"]), work=int(r["work"]), calls=1)
        elif policy in ("greedy", "history"):
            paired[name, policy].append(r)
    check(len(history) == 9 and sum(z["calls"] for z in history.values()) == 16*108, "training size")
    for r in rows(pilot, "u29-history.tsv"):
        z = history[int(r["gap"]), r["action"]]
        check(all(int(r[f]) == z[f] for f in ("calls", "gain", "work")) and
              int(r["rate"]) == z["gain"]*QUOTA//z["work"], "training drift")
    rates = {k: Fraction(z["gain"]*QUOTA, z["work"]) for k, z in history.items()}
    bills = {(r["region"], int(r["calls"]), r["policy"]): int(r["work"])
             for r in rows(pilot, "u29-endpoints.tsv")}
    caps = {(name, limit): min(bills[name, limit, p] for p in POLICIES)
            for name in held for limit in LIMITS}
    for r in rows(pilot, "u29-debit.tsv"):
        check(caps[r["region"], int(r["budget"])] == int(r["common"]), "changed debit cap")
    return windows, rates, paired, caps


@dataclass(frozen=True)
class Event:
    slot: int
    flexible: int
    versions: tuple
    idle: int
    estimates: tuple
    rates: tuple
    preferred: str
    action: str
    charges: tuple
    cost: int
    spent: int
    gain: int
    result: Reading

    def export(self):
        return (self.slot, self.flexible, *self.versions, self.idle, *self.estimates, *self.rates,
                self.preferred, self.action, *self.charges, self.cost, self.spent, self.gain,
                *astuple(self.result))


def schedule(r, arm, learned):
    policy, rounding, guard = arm
    w = Walk(r, False)
    last = dict.fromkeys(ACTIONS, Fraction(0))
    empty = None
    trace = []
    for i in range(LIMITS[-1]):
        before = w.read()
        versions = w.proof.version, w.chart.version
        # A zero-debit P drained all offered seeds. Only a committed proof
        # expansion or a chart installation can change its inputs before
        # another P. The scheduler has no access to pending profile data.
        idle = int(empty == versions)
        estimates = {k: w.estimate(k) for k in ACTIONS}
        gap = min(2, before.score-before.lower)
        rate = {k: last[k] if policy == "greedy" else learned[gap, k] for k in ACTIONS}
        if rounding == "floor":
            rate = {k: v.numerator//v.denominator for k, v in rate.items()}

        def rank(k):
            return bool(estimates[k]), rate[k], -w.visits[k], -w.history.get(k, (0, 0))[1]

        flex = int(i % 12 >= 6)
        preferred = max(ACTIONS, key=rank) if flex else ACTIONS[i % 3]
        chosen = max("BG", key=rank) if guard and idle and flex and preferred == "P" else preferred
        bill, y = w.execute(chosen)
        work = bill.total()
        check(0 <= work <= estimates[chosen] <= QUOTA, "action overdraft")
        if chosen == "P":
            check(not idle or not work, "stale idle marker")
            empty = None if work else versions
        gain = before.gain(y)
        last[chosen] = Fraction(gain*QUOTA, max(1, work))
        trace.append(Event(i+1, flex, versions, idle, tuple(estimates.values()), tuple(rate.values()),
                           preferred, chosen, tuple(bill[k] for k in BILL), work, w.meter.total(), gain, y))
    return trace


def original(trace, saved):
    for e, row in zip(trace, saved, strict=True):
        check(e.action == row["action"] and int(row["slot"]) == e.slot and
              e.charges == tuple(int(row[x]) for x in BILL) and e.cost == int(row["work"]) and
              e.gain == int(row["gain"]) and astuple(e.result) == tuple(int(row[k]) for k in KEYS.split()),
              "original policy replay differs")


def endpoints(traces, pilot_caps, region):
    targets = defaultdict(list)
    for limit in LIMITS:
        cap = min(pilot_caps[region, limit], *(tr[limit-1].spent for tr in traces.values()))
        for arm, tr in traces.items():
            stop = max(e.slot for e in tr[:limit] if e.spent <= cap)
            targets[arm, limit].append(("quota", limit, QUOTA*limit))
            targets[arm, stop].append(("debit", limit, cap))
    return targets


def replay(r, arm, trace, targets, oracle, points, aggregate):
    w = Walk(r, False)
    totals = Counter()
    for e in trace:
        check(e.versions == (w.proof.version, w.chart.version), "state drift")
        if e.action != e.preferred:
            check(arm[-1] and e.flexible and e.idle and e.preferred == "P", "invalid redirection")
            # This counterfactual is checked after scheduling. It must spend
            # no vector joins and cannot contribute any result to the state.
            probe = w.fork()
            bill, y = probe.execute("P")
            check(bill.total() == 0 and y == w.read(), "guard suppressed a useful call")
        before = w.read()
        bill, y = w.execute(e.action)
        check(e.charges == tuple(bill[x] for x in BILL) and bill.total() == e.cost and
              w.meter.total() == e.spent and before.gain(y) == e.gain and y == e.result, "replay drift")
        totals.update(bill)
        totals.update(calls=1, work=e.cost, noop=e.cost == 0, flex_noop=e.flexible and not e.cost,
                      flex_idle=e.flexible and e.idle and e.action == "P", redirected=e.action != e.preferred)
        totals[e.action] += 1
        for mode, limit, cap in targets.get((arm, e.slot), ()):
            oracle.audit(w)
            champion = min(b.best for b in w.boards.values() if b.score == y.score)
            check(r.full(champion) == y.score, "full witness drift")
            best, optima = oracle.best, oracle.count
            check(e.spent <= cap and e.slot <= limit, "budget exceeded")
            points.append((r.name, *arm, mode, limit, cap, *(totals[k] for k in COUNT.split()),
                           *astuple(y), best, optima, encode(champion)))
            group = aggregate[mode, limit, *arm]
            group.update(totals)
            group.update(regions=1, cap=cap, reached=y.score == best, gap=y.score-best,
                         score_proved=y.lower == y.score, lb_gap=best-y.lower, strict=y.strict,
                         upper_excess=y.upper-optima, missing=optima-(y.known if y.score == best else 0),
                         all_found=y.score == best and y.known == optima, count_proved=y.known == y.upper)


def main(out, data, pilot):
    windows, learned, paired, caps = inputs(pilot)
    out.mkdir()
    universe = Universe()
    actions, points, timing = [], [], []
    aggregate = defaultdict(Counter)
    for r in regions(data):
        if r.dev:
            continue
        row = windows[r.name]
        check(r.base.pin == row["input"] and encode(r.start) == row["tree"] and
              ",".join(f"{t[0]:x}" for t in r.blocks) == row["blocks"] and
              (r.score, r.lower) == (int(row["score"]), int(row["lower"])), "boundary drift")
        traces = {}
        for arm in ARMS:
            wall, cpu = time.perf_counter(), time.process_time()
            trace = traces[arm] = schedule(r, arm, learned)
            timing.append((r.name, *arm, round(time.process_time()-cpu, 6), round(time.perf_counter()-wall, 6),
                           resource.getrusage(resource.RUSAGE_SELF).ru_maxrss))
            actions.extend((r.name, *arm, *e.export()) for e in trace)
        # No outcome, debit cutoff or oracle measurement reaches a policy.
        for p in ("greedy", "history"):
            original(traces[p, "floor", 0], paired.pop((r.name, p)))
        selected = endpoints(traces, caps, r.name)
        oracle = Oracle(universe, r)
        check((oracle.best, oracle.count) == (int(row["best"]), int(row["optima"])), "oracle drift")
        for arm, trace in traces.items():
            replay(r, arm, trace, selected, oracle, points, aggregate)
        print(r.name, "audited", len(points), flush=True)
    check(not paired and len(points) == 24*len(ARMS)*6 and len(actions) == 24*len(ARMS)*108,
          "incomplete panel")
    summary = []
    for mode, limit, arm in product(("quota", "debit"), LIMITS, ARMS):
        key = mode, limit, *arm
        z = aggregate[key]
        check(z["regions"] == 24 and (not arm[-1] or not z["flex_idle"]), "bad aggregate")
        summary.append((*key, *(z[k] for k in SUMMARY.split()[5:])))
    for name, header, values in (("u29-guard", SUMMARY, summary), ("u29-guard-actions", ACTION, actions),
                                 ("u29-guard-checkpoints", POINT, points),
                                 ("timing", "region "+CONFIG+" cpu_s wall_s cumulative_peak_kib", timing)):
        check(all(len(x) == len(header.split()) for x in values), "bad columns")
        table(out/(name+".tsv"), header, values)


if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    for name in ("out", "data", "pilot"):
        cli.add_argument(name, type=Path)
    a = cli.parse_args()
    main(a.out.resolve(), a.data.resolve(), a.pilot.resolve())
