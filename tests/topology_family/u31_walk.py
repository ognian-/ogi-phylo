"""Cross the registered U31 starts and price charts, without access to labels."""
from argparse import ArgumentParser
from collections import Counter
from copy import copy
from dataclasses import astuple
from hashlib import sha256
from itertools import product
from pathlib import Path
from time import perf_counter_ns, process_time_ns

from campaign import table
from optimal import check
from u29_region import encode, volume
from u29_walk import Reading
from u30_axis import exchange
from u30_filter import Screen
from u30_joint import BILL
from u30_run import rows, STATUS
from u30_suffix import Chart, Recorder, Refusal, trace
from u30_walk import Engine
from u31_windows import Local, LOCK

STARTS = ("start", "P", "PB", "reset")
ARMS = list(product(STARTS, range(2), range(2)))
KEY = "region arm screened rotate"
STAGE = KEY+" step work "+STATUS+" champion"
CHART = KEY+" direction physical setup proof return "+BILL+" total omitted domains status nodes rules roots"
TIMER = KEY+" step cpu_ns wall_ns"


def initial(r):
    total = volume((r.all,))
    return Reading(r.score, r.lower, total if r.score > r.lower else 0, total, 1)


def attempt(r, arm, screen, rotate):
    cpu, wall = process_time_ns(), perf_counter_ns()
    head = (r.name, arm, screen, rotate)
    states, times = [], []
    def save(step, work):
        states.append((*head, step, work, *astuple(state), encode(witness)))
        times.append((*head, step, process_time_ns()-cpu, perf_counter_ns()-wall))

    state, witness = initial(r), r.start
    physical = setup = proof = returned = bit = 0
    if arm != "start":
        e = Engine(r, False)
        _, state = e.execute("P")
        physical, witness = e.meter.total(), e.boards["P"].best
        save("P", physical)

    view = copy(r)
    if rotate:
        directions = {0: r.above, **r.tips}
        _, bit = min((sum(r.f.join(x, y)[1] for y in directions.values()), b)
                     for b, x in directions.items())
        view.tips = r.tips.copy()
        if bit:
            view.above, view.tips[bit] = r.tips[bit], r.above
        setup = len(directions)**2+r.size
        check(view.price(exchange(witness, bit)) == state.score, "changed witness")

    domains = [(r.all,)]
    if arm in ("PB", "reset"):
        view.start, view.score = exchange(witness, bit), state.score
        if bit:
            view.lower = view.price((view.all,))
            setup += r.size
        e = Engine(view, False)
        board = Recorder(view)
        board.operation = "B"
        e.boards = dict.fromkeys("PBG", board)
        _, read = e.execute("B")
        proof = e.meter.total()
        # A first split can materialize ties on small synthetic windows.
        # Neither the signed cover nor explicit witnesses are additive.
        known = read.known
        if read.score == state.score:
            known = max(known, state.known)
        low = max(state.lower, read.lower)
        state = Reading(read.score, low, 0 if low == read.score else read.strict, read.upper, known)
        if board.best != view.start:
            witness = exchange(board.best, bit)
            proof += r.size
            check(r.price(witness) == state.score, "proof return failed")
        if arm == "PB":
            domains = sorted(t for floor, neg, t in e.proof.queue if floor <= state.score)
            domains += sorted(t for t, price in board.done.items() if price == state.score)
            check(sum(map(volume, domains)) == state.upper, "changed proof cover")
        save("B", physical+setup+proof)

    prefix = physical+setup+proof
    budget = 216*r.quota
    reserve = r.size if rotate else 0
    solver = Screen if screen else Chart
    chart = solver(view, state.score, budget-prefix-reserve)
    tag, lines, heads = "refused", [], "-"
    try:
        roster, score, first = chart.solve(domains)
        answer = exchange(first, bit) if rotate else first
        if rotate:
            check(r.price(answer) == score, "lost physical price")
        count = sum(node.count for node in roster)
        check(state.lower <= score <= state.score and 1 <= count <= state.upper
              and (score < state.score or count >= state.known), "invalid chart result")
        lines, heads = trace(roster)
        witness, state = answer, Reading(score, score, 0, count, count)
        tag, returned = "complete", reserve
    except Refusal:
        pass
    total = prefix+chart.meter.total()+returned
    check(total <= budget, "work overdraft")
    save(tag, total)
    entry = (*head, bit, physical, setup, proof, returned, *(chart.meter[k] for k in BILL.split()),
             total, getattr(chart, "omitted", 0), len(domains), tag, len(lines),
             sum(v[3].count("/") for v in lines), heads)
    return entry, states, times, [(*head, *line) for line in lines]


def returns(r):
    # Reacquire identical prefixes for the controls. Both keep committed
    # updates to the best tree. Only seeding from offers is switched off.
    for prefix in ("P", "PB", "PG", "PBG"):
        for active in ((0,) if prefix == "P" else (0, 1)):
            e = Engine(r, False)
            for op in prefix:
                _, x = e.execute(op)
            e.proof_donor = e.grammar_donor = bool(active)
            e.signals.clear()
            first = e.meter.total()
            debit, y = e.execute("P")
            yield (r.name, prefix, active, first, x.score, x.known, debit.total(), y.score, y.known,
                   *(e.signals[k] for k in ("local", "tie", "proof", "grammar", "proof_gain", "grammar_gain")),
                   encode(e.boards["P"].best))


RETURN = ("region prefix active paid before known work after union local tie proof grammar "
          "proof_gain grammar_gain champion")


def run(folder):
    check(sha256((folder.parent/"registered.txt").read_bytes()).hexdigest() == LOCK, "protocol drift")
    result, ledger, costs, dags, gains = [], [], [], [], []
    for i, row in enumerate(rows(folder/"inputs.tsv")):
        r = Local(row)
        shift = i % len(ARMS)
        for args in ARMS[shift:]+ARMS[:shift]:
            entry, states, timers, graph = attempt(r, *args)
            result.append(entry)
            ledger.extend(states)
            costs.extend(timers)
            dags.extend(graph)
            print(*entry[:4], *entry[-7:-2], *states[-1][6:11], flush=True)
        gains.extend(returns(r))
    table(folder/"runs.tsv", CHART, result)
    table(folder/"ledger.tsv", STAGE, ledger)
    table(folder/"clocks.tsv", TIMER, costs)
    table(folder/"dag.tsv", KEY+" node mask count edges", dags)
    table(folder/"returns.tsv", RETURN, gains)


if __name__ == "__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("folder", type=Path)
    run(p.parse_args().folder)
