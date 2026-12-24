"""Prospective paired trajectories. Save observations before seeing any oracle."""
from argparse import ArgumentParser
from dataclasses import astuple
import csv
from fractions import Fraction
from hashlib import sha256
from pathlib import Path
import resource
import time

from campaign import table
from optimal import check
from u29_region import PUB, encode, volume
from u29_walk import ACTIONS
from u30_account import Account, key
from u30_walk import Engine
from u30_window import regions

LOCK = "d51c21881bd6cb3c589a8c625612988e60f123cb7722533fc4fc007f7e029174"
POLICIES = ("independent", "round", "bp", "greedy", "history")
TURNS = 144
CHARGES = "physical proof chart verify".split()
LABEL = "region policy slot"
STATUS = "score lower strict upper known"
TURN = (LABEL+" parent idle rate_P rate_B rate_G preferred action "+" ".join(CHARGES)+
        " gain work spent "+STATUS+" frontier version chart_score count rules grammar offered "
        "pending cursor pos commit physical_ties outside champion")
TIMER = LABEL+" cpu_ns wall_ns peak_kib"
INPUT = ("region case start size input raw score lower fresh offset columns quota span blocks tree total")
SIGNAL = "region policy local tie proof grammar local_gain tie_gain proof_gain grammar_gain"


def rows(path):
    with path.open() as stream:
        return list(csv.DictReader(stream, delimiter="\t"))


def rates():
    path = PUB/"A29-B29/u29-history.tsv"
    check(sha256(path.read_bytes()).hexdigest() ==
          "d39155b4163c7452344c7ed7b2437d306cd2fffb47eccd1bf37d05f31da796ba", "history drift")
    return {(int(r["gap"]), r["action"]): Fraction(int(r["gain"]), int(r["work"])) for r in rows(path)}


def decide(policy, slot, idle, rank):
    if (slot-1) % 12 < 6 or policy in ("round", "independent"):
        preferred = ACTIONS[(slot-1) % 3]
    elif policy == "bp":
        preferred = "BP"[(slot-1) % 2]
    else:
        preferred = max(ACTIONS, key=rank)
        if idle and preferred == "P":
            return preferred, max("BG", key=rank)
    return preferred, preferred


def trajectory(r, policy, learned):
    start = time.perf_counter_ns()
    cpu = time.process_time_ns()
    w = Engine(r, policy == "independent")
    now = w.read()
    empty = None
    menus, turns, times, saved = {}, [], [], []
    names = {}

    def menu(rules):
        if rules not in names:
            address = key(r.name, sorted(rules))
            names[rules] = address
            menus[address] = rules
        return names[rules]

    def observe():
        c = w.chart
        pending = menu(c.pending) if c.task is not None else "-"
        pos = (c.cursor, c.pos) if c.task is not None else (0, 0)
        # Bind the sequence number, proof epoch and queued offers as well as
        # the priced support. A second visit to equal support can owe more.
        return Account(r.name+"/"+policy, menu(c.active),
                       key(w.clock, w.proof.version, c.version, w.meter.total()),
                       key(pending, *pos, sorted(c.pool-c.active)))

    state = observe()
    for slot in range(1, TURNS+1):
        parent = state.address()
        versions = w.proof.version, w.chart.version
        idle = int(versions == empty)
        gap = min(2, now.score-now.lower)
        rate = {k: (learned[gap, k] if policy == "history" else
                    w.history.get(k, (Fraction(0), 0))[0]) for k in ACTIONS}

        def rank(k):
            return bool(w.estimate(k)), rate[k], -w.visits[k], -w.history.get(k, (0, 0))[1]

        preferred, op = decide(policy, slot, idle, rank)
        estimate = w.estimate(op)
        bill, after = w.execute(op)
        cost = bill.total()
        state.accept(parent, cost, estimate)
        if op == "P":
            check(not idle or not cost, "stale empty marker")
            empty = None if cost else versions
        state = observe()
        c = w.chart
        pending, cursor, pos = (menu(c.pending), c.cursor, c.pos) if c.task is not None else ("-", 0, 0)
        champion = min(b.best for b in w.boards.values() if b.score == after.score)
        turns.append((r.name, policy, slot, parent, idle, *rate.values(), preferred, op,
                      *(bill[k] for k in CHARGES), now.gain(after), cost, w.meter.total(), *astuple(after),
                      w.proof.version, c.version, c.score, c.count, len(c.active), state.grammar,
                      len(c.pool), pending, cursor, pos, state.address(), len(w.explicit), len(w.outside),
                      encode(champion)))
        # Retain the additions for the independent union check. Menus are immutable.
        saved.extend((r.name, policy, slot, encode(t)) for t in w.added)
        w.added.clear()
        now = after
        times.append((r.name, policy, slot, time.process_time_ns()-cpu, time.perf_counter_ns()-start,
                      resource.getrusage(resource.RUSAGE_SELF).ru_maxrss))

    return turns, times, menus, saved, (r.name, policy, *(w.signals[k] for k in SIGNAL.split()[2:]))


def acquire(dest, data):
    dest.mkdir()
    learned = rates()
    inputs, messages, signals, actions, clocks, ties, versions = [], [], [], [], [], [], []
    for i, r in enumerate(regions(data)):
        inputs.append((r.name, r.case, r.start_kind, r.size, r.base.pin, r.base.raw, r.score, r.lower,
                       r.fresh, r.offset, len(r.columns), r.quota, format(r.span, "x"),
                       ",".join(format(t[0], "x") for t in r.blocks), encode(r.start), volume((r.all,))))
        messages.append((r.name, *(format(v, "x") for v in (r.above, *r.tips.values()))))
        seen = set()
        j = i % len(POLICIES)
        for policy in POLICIES[j:]+POLICIES[:j]:
            turns, times, menus, saved, sig = trajectory(r, policy, learned)
            for name in sorted(menus.keys()-seen):
                versions.append((r.name, name, ",".join(f"{a}/{b}" for _, a, b in sorted(menus[name]))))
            seen.update(menus)
            actions.extend(turns)
            clocks.extend(times)
            ties.extend(saved)
            signals.append(sig)
            print(r.name, r.fresh, len(r.columns), policy, times[-1][-3]//10**6, "ms CPU", flush=True)
    table(dest/"inputs.tsv", INPUT, inputs)
    table(dest/"messages.tsv", "region above tips", ((k, v, ",".join(t)) for k, v, *t in messages))
    table(dest/"menus.tsv", "region grammar productions", versions)
    table(dest/"turns.tsv", TURN, actions)
    table(dest/"timing.tsv", TIMER, clocks)
    table(dest/"additions.tsv", LABEL+" tree", sorted(ties))
    table(dest/"u30-signals.tsv", SIGNAL, signals)


if __name__ == "__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("out", type=Path)
    p.add_argument("data", type=Path)
    a = p.parse_args()
    check(sha256((a.out.parent/"registered.txt").read_bytes()).hexdigest() == LOCK, "changed protocol")
    acquire(a.out, a.data)
