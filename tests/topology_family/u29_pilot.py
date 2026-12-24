"""Prospective five-way policy comparison, with paid speculative execution."""
import argparse
from collections import Counter, defaultdict
from dataclasses import astuple
from hashlib import sha256
from pathlib import Path
import resource
import time

from campaign import table
from optimal import check
from u29_oracle import Oracle, Universe
from u29_region import encode, regions
from u29_walk import Walk, ACTIONS, QUOTA

LIMITS = (12, 36, 108)
POLICIES = ("independent", "round", "greedy", "history", "lookahead")
PAIRS = ("PG", "BP", "GB")
KEY = "score lower strict upper known"
EVENT = ("region policy slot trial retained action estimate work gain before_score before_lower "
         "before_strict before_upper before_known " + KEY +
         " physical proof chart verify proof_version grammar_version pool active pending")
SNAP = ("region policy calls reserved work rolled noop P B G physical proof chart verify " + KEY +
        " grammar_score grammar_count version proof_version pending active seen via_proof via_grammar "
        "gain_proof gain_grammar witness rules")


def context(r):
    return min(r.score-r.lower, 2)


def digest(x):
    return sha256(repr(x).encode()).hexdigest()


class Scheduler:
    def __init__(self):
        self.dev = defaultdict(Counter)
        self.events, self.alternatives = [], []
        self.endpoints, self.costs, self.profile = [], [], []

    def predicted(self, policy, w):
        if policy == "greedy":
            return {k: w.history.get(k, (0, 0))[0] for k in ACTIONS}
        values = {}
        for k in ACTIONS:
            data = self.dev[context(w.read()), k]
            values[k] = data["gain"]*QUOTA//max(1, data["work"])
        return values

    def choose(self, policy, w):
        rate = self.predicted(policy, w)
        return max(ACTIONS, key=lambda a: (bool(w.estimate(a)), rate[a], -w.visits[a],
                                            -w.history.get(a, (0, 0))[1]))

    def ask(self, policy, w, k, trial, step):
        before, estimate = w.read(), w.estimate(k)
        bill, y = w.execute(k)
        check(bill.total() <= estimate, "unexpected bill")
        gain = before.gain(y)
        if w.r.dev and policy == "round":
            self.dev[context(before), k].update(gain=gain, work=bill.total(), calls=1)
        return [w.r.name, policy, step, trial, 1, k, estimate, bill.total(), gain, *astuple(before),
                *astuple(y), *(bill[t] for t in ("physical", "proof", "chart", "verify")),
                w.proof.version, w.chart.version, len(w.chart.pool), len(w.chart.active),
                int(w.chart.task is not None)]

    def alternatives_from(self, w, policy, step):
        before = w.read()
        trials = []
        for i, actions in enumerate(PAIRS):
            alt = w.fork()
            events = [self.ask(policy, alt, k, actions, step+2*i+j+1) for j, k in enumerate(actions)]
            trials.append((alt, events))
        check(before == w.read(), "rollback changed committed reading")
        win = max(range(3), key=lambda j: trials[j][0].read().order())
        for j, (_, events) in enumerate(trials):
            for e in events:
                e[4] = int(win == j)
        return trials, win

    def online(self, r, policy):
        wall, cpu = time.perf_counter(), time.process_time()
        w = Walk(r, policy == "independent")
        slot, spent, sunk, noop = 0, 0, 0, 0
        actual, calls = Counter(), Counter()
        checkpoints = []
        trace = [(0, 0, *astuple(w.read()))]
        while slot < LIMITS[-1]:
            if policy == "lookahead" and slot % 12 == 6:
                trials, win = self.alternatives_from(w, policy, slot)
                w = trials[win][0]
                batch = [e for _, events in trials for e in events]
            else:
                k = ACTIONS[slot % 3] if slot % 12 < 6 or policy in ("independent", "round") else self.choose(policy, w)
                batch = [self.ask(policy, w, k, "-", slot+1)]
            for e in batch:
                calls[e[5]] += 1
                spent += e[7]
                sunk += (1-e[4])*e[7]
                noop += e[7] == 0
                actual.update(dict(zip(("physical", "proof", "chart", "verify"), e[-9:-5], strict=True)))
                self.events.append(e)
            slot += len(batch)
            check(spent == actual.total() == w.meter.total()+sunk, "work or rollback leak")
            trace.append((spent, slot, *astuple(w.read())))
            if slot in LIMITS:
                y, c = w.read(), w.chart
                champion = min(b.best for b in w.boards.values() if b.score == y.score)
                self.endpoints.append((r.name, policy, slot, QUOTA*slot, spent, sunk, noop,
                                       *(calls[k] for k in ACTIONS),
                                       *(actual[k] for k in ("physical", "proof", "chart", "verify")),
                                       *astuple(y), c.score, c.count, c.version, w.proof.version,
                                       int(c.task is not None), len(c.active), len(w.seen),
                                       *(w.signals[k] for k in ("proof", "grammar", "proof_gain", "grammar_gain")),
                                       encode(champion), digest(sorted(c.active))))
                checkpoints.append((slot, w.fork(), champion))
        self.profile.append((r.name, policy, round(time.process_time()-cpu, 6),
                             round(time.perf_counter()-wall, 6), resource.getrusage(resource.RUSAGE_SELF).ru_maxrss))
        return checkpoints, trace

    def forecast(self, w, slot):
        predictions = {p: self.choose(p, w) for p in ("greedy", "history")}
        trials, best = self.alternatives_from(w, "offline", slot)
        for j, (alt, events) in enumerate(trials):
            self.alternatives.append((w.r.name, slot, PAIRS[j], sum(e[7] for e in events),
                                      *(int(PAIRS[j][0] == predictions[p]) for p in ("greedy", "history")),
                                      int(alt.read().order() == trials[best][0].read().order()),
                                      *astuple(alt.read())))

    def history(self):
        return [(gap, k, d["calls"], d["work"], d["gain"], d["gain"]*QUOTA//max(1, d["work"]))
                for (gap, k), d in sorted(self.dev.items()) if d["calls"]]


def main(out, data):
    out.mkdir()
    u, schedule = Universe(), Scheduler()
    regions_out, freeze = [], None
    for r in regions(data):
        if not r.dev and freeze is None:
            freeze = schedule.history()
            table(out/"u29-history.tsv", "gap action calls work gain rate", freeze)
        jobs = {p: schedule.online(r, p) for p in (("round",) if r.dev else POLICIES)}
        if not r.dev:
            for slot, state, _ in jobs["round"][0]:
                schedule.forecast(state, slot)
            for stop in LIMITS:
                common = min(max(x[0] for x in trace if x[1] <= stop) for _, trace in jobs.values())
                for p, (_, trace) in jobs.items():
                    row = max(x for x in trace if x[0] <= common and x[1] <= stop)
                    schedule.costs.append((r.name, p, stop, common, *row))
        # Future outcomes are unavailable to every action and forecast.
        truth = Oracle(u, r)
        for checkpoints, _ in jobs.values():
            for _, state, champion in checkpoints:
                truth.audit(state)
                check(r.full(champion) == state.read().score, "full tree score mismatch")
        regions_out.append((r.name, r.case, r.start_kind, int(r.dev), r.base.pin, r.base.raw, r.score, r.lower,
                            len(r.columns), r.span.bit_count(), ",".join(f"{k[0]:x}" for k in r.blocks),
                            encode(r.start), u.n, truth.best, truth.count, len(truth.scanned)))
        print(r.name, r.score, r.lower, truth.best, truth.count, flush=True)
        for path, headings, values in (
                ("u29-windows", "region case start dev input raw score lower columns span blocks tree all best optima audited", regions_out),
                ("u29-endpoints", SNAP, schedule.endpoints),
                ("u29-debit", "region policy budget common work calls "+KEY, schedule.costs),
                ("u29-branches", "region calls route work greedy history best "+KEY, schedule.alternatives),
                ("timing", "region policy cpu_s wall_s cumulative_peak_kib", schedule.profile)):
            table(out/(path+".tsv"), headings, values)
    check(schedule.history() == freeze, "held-out results changed scheduling")
    table(out/"actions.tsv", EVENT, schedule.events)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("out", type=Path)
    p.add_argument("data", type=Path)
    args = p.parse_args()
    main(args.out, args.data)
