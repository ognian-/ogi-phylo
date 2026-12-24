"""Transfer the first 49 physical cuts to an entire positive cover of rank 502.

This is a distinct topology-count experiment. The integer search does
not supply subtree sizes or license pruning on any piece of the cover.
"""
from argparse import ArgumentParser
from collections import Counter
from pathlib import Path
from tempfile import TemporaryDirectory

from a19_repack import check, masks, pin, records
from a19_repack_rows import terms, parse_terms
from a24_volume import Factors
from a27_events import coupling
from a27_modes_base import current
from a27_soft import strengthen
from a28_cut_round import scheme
from a28_cut_support import Support
from a28_reprice import Results
from a28_tail import Budget, Overflow
from a28_tight import install, verify_rows
from a29_condition import condition
from a29_data import Panel
from a29_groups import groups
from a29_price import EXTENSION
from a29_signed import partition
from a29_tail import Meter, count
from a30_leaves import separate as disjoint
from u29_exchange import A28, rows
from u29_return import signed
from u30_frontier import A29, bridge, separate

RANK = 502
RESOURCES = (250000, 1500000, 150000)
LABEL = "rank box piece path group leaf"
BID = LABEL+" bank rows pivots paid threshold loss status products scans slots bound weights"
GROUP = "rank box piece path group incoming leaves used refused plain returned best"


def licensed(s, data):
    src = data/A29/"unified"
    g = Support(s)
    bank, raw = bridge(g, s, data/A28/"cuts", src)
    pressure = Counter()
    for r in rows(src/"transfer/witnesses.tsv"):
        if int(r["rank"]) == RANK and r["bank"] == "bridge-2":
            pressure.update({j: max(0, v) for j, v in signed(r["residual"]).items()})
    bank.extend(separate(g, s, parse_terms(raw), pressure, RANK, 1, [], [], []))
    check(len(bank) == len(set(bank)) == 49, "unexpected return")
    index = {i: j for j, i in enumerate(s.b.copies)}
    return g.model, [(tuple((index[i], fee) for i, fee in body), rhs) for body, rhs in bank]


def round_trip(q, u, v, weights):
    f = Factors(297, u, frozenset())
    _, threshold, fee, loss = scheme(f, q.prove(weights), 8, Budget())
    meter = Meter(*RESOURCES)
    status, value = "ok", f.total
    try:
        job = condition(u, v, ((threshold, fee),), meter)
        value = count(297, *job, meter) if job is not None else 0
    except Overflow as exc:
        # A refusal keeps even the resolutions forbidden by this piece.
        status = str(exc)
    check(0 <= value <= f.total, "outside relaxed support")
    return threshold, loss, status, meter.products, meter.scans, meter.slots, value


def relaxed(q, u, weights):
    """Keep the licensed charges, omit explicit prohibitions in the tail only."""
    f = Factors(297, u, frozenset())
    _, h, fee, _ = scheme(f, q.prove(weights), 8, Budget())
    meter = Meter(750000, 4000000, 400000)
    status, value = "ok", f.total
    try:
        job = condition(u, frozenset(), ((h, fee),), meter)
        if job is None:
            value = 0
        else:
            value = count(297, *job, meter)
    except Overflow as exc:
        status = str(exc)
    check(0 <= value <= f.total, "outside relaxed support")
    return status, meter.products, meter.scans, meter.slots, value


def run(work, data, fit, fill):
    work.mkdir(exist_ok=not fit)
    source = data/A29/"proof/extension"
    pin(source/"third.tsv", "b651e625dc3db805a11c6511b9ecdbacfdb2f1b18bf97c965ba717df8934370c")
    pin(source/"d10-groups.tsv", "19fb5ce84c93091efa187d3bfe7c11db43b96c5a86c36e6180fbbd01472afdcc")
    panel = Panel(source, data, EXTENSION)
    start = {int(r["group"]): int(r["final"]) for r in rows(source/"d10-groups.tsv")
             if int(r["rank"]) == RANK}
    check([k for k in start if start[k]] == [1, 2], "different positive groups")
    with TemporaryDirectory() as tmp:
        s = current(Path(tmp), data)
    install(s.b)
    s.setup(RANK)
    parent = s.k
    outer = s.panel[parent]
    check(outer[0][:2] == panel.parents[RANK], "different parent")
    model, returns = licensed(s, data)
    panels = Results(work/"leaves.tsv", LABEL+" required forbidden", not fit)
    bids = Results(work/"bids.tsv", BID, not fit)
    ledger = Results(work/"u30-groups.tsv", GROUP, not fit)
    if not fit:
        prices = iter(records(work/"bids.tsv", BID.split()))
        audit = Results(work/"relaxed.tsv", LABEL+" bank status products scans slots bound", not fill)
        refined = Results(work/"u30-relaxed.tsv", GROUP, not fill)
    for addr, _, _, size, _, need, ban, poly in groups(panel, RANK):
        group = addr[-1]
        if not start[group]:
            continue
        positive = partition(poly)[1]
        check(len(positive) == size and all(z == 1 for z, _, _ in positive), "wrong partition")
        shapes = [(a, b | ban) for _, a, b in positive]
        disjoint(shapes)
        stats = Counter()
        for leaf, (u, v) in enumerate(shapes, 1):
            head = (RANK, *parent, group, leaf)
            check(outer[0][0] <= need <= u and outer[0][1] <= ban <= v and not u & v, "lost signs")
            panels.add((*head, masks(u), masks(v)))
            s.panel[parent] = ((u, v, *outer[0][2:]), *outer[1:])
            s.setup(RANK)
            q, _ = (coupling if fit else verify_rows)(s)
            strengthen(q, model, s.b, u)
            old = len(q.rows)
            pair, common = [], []
            for name in ("plain", "returned"):
                if name == "returned":
                    q.rows.extend(returns)
                if fit:
                    check(len(q.objective) == len(q.bounds), "objective shape")
                    weights, pivots = q.propose()
                else:
                    line = next(prices)
                    weights, pivots = parse_terms(line["weights"]), int(line["pivots"])
                result = round_trip(q, u, v, weights)
                paid = sum(i >= old for i in weights)
                check(pivots >= 0, "negative pivot count")
                bids.add((*head, name, len(q.rows), pivots, paid, *result, terms(weights)))
                stats["used"] += bool(paid)
                stats["refused"] += result[2] != "ok"
                stats[name] += result[-1]
                pair.append(result[-1])
                if not fit:
                    value = result[-1]
                    if result[2] != "ok":
                        reply = relaxed(q, u, weights)
                        audit.add((*head, name, *reply))
                        stats["unresolved"] += reply[0] != "ok"
                        value = min(value, reply[-1])
                    common.append(value)
                    stats["new_"+name] += value
            stats["best"] += min(pair)
            if common:
                stats["union"] += min(common)
            print(group, leaf, stats["used"], stats["refused"], *(len(str(v)) for v in pair), flush=True)
        ledger.add((RANK, *parent, group, start[group], size, stats["used"], stats["refused"],
                    stats["plain"], stats["returned"], min(start[group], stats["best"])))
        if not fit:
            refined.add((RANK, *parent, group, start[group], size, stats["used"], stats["unresolved"],
                         stats["new_plain"], stats["new_returned"], min(start[group], stats["union"])))
    if not fit:
        check(next(prices, None) is None, "foreign bid")
        audit.finish()
        refined.finish()
    for log in (panels, bids, ledger):
        log.finish()


if __name__ == "__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("work", type=Path)
    p.add_argument("data", type=Path)
    mode = p.add_mutually_exclusive_group()
    mode.add_argument("--fit", action="store_true")
    mode.add_argument("--fill", action="store_true")
    args = p.parse_args()
    run(args.work, args.data, args.fit, args.fill)
