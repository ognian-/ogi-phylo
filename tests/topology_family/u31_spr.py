"""Retrospective U31 study. Price paid SPR moves before the screened chart."""
from argparse import ArgumentParser
from copy import copy
from pathlib import Path

from campaign import table
from optimal import check
from u29_region import encode, nn, nodes, pair
from u30_axis import exchange
from u30_filter import Screen
from u30_run import rows
from u30_suffix import Refusal, expand, trace
from u30_walk import Engine
from u31_check import digest
from u31_windows import Local


def regrafts(tree):
    # Cut a non-root branch, suppress its parent, then insert above
    # every node of the remaining tree, including the old root.
    results = set()
    for parent in nodes(tree):
        if len(parent) == 1:
            continue
        for branch, other in (parent[1:], parent[:0:-1]):
            def cut(t):
                if t is parent:
                    return other
                if not (t[0] & branch[0]):
                    return t
                return pair(cut(t[1]), cut(t[2]))
            rem = cut(tree)
            def insert(t):
                yield pair(t,branch)
                if len(t) == 3:
                    for part in insert(t[1]):
                        yield pair(part,t[2])
                    for part in insert(t[2]):
                        yield pair(t[1],part)
            results.update(insert(rem))
    results.remove(tree)
    check(set(nn(tree)) <= results, "SPR lost an NNI")
    return results


def search(r, prefix, limit):
    engine = Engine(r, False)
    for op in prefix:
        _, p = engine.execute(op)
    board = engine.boards["P"]
    trials = seen = stages = 0
    prefix_work = engine.meter.total()
    for _ in range(limit):
        if p.lower == board.score:
            break
        before = board.score
        batch = regrafts(board.best)
        stages += 1
        trials += len(batch)
        for t in sorted(batch-engine.seen):
            engine.seen.add(t)
            board.admit(t,r.price(t))
            seen += 1
        if before == board.score:
            break
    price, witness = board.score, board.best
    return (prefix_work,p.score,stages,trials,seen,seen*r.size,price), witness


def job(r, prefix, limit):
    log, witness = search(r, prefix, limit)
    prefix_work,_,_,_,seen,_,price = log
    directions = {0:r.above, **r.tips}
    _,bit = min((sum(r.f.join(x,y)[1] for y in directions.values()), b) for b,x in directions.items())
    view = copy(r)
    view.tips = r.tips.copy()
    if bit:
        view.tips[bit], view.above = r.above, r.tips[bit]
    setup = len(directions)**2+r.size
    check(view.price(exchange(witness,bit)) == price, "bad transferred score")
    start = prefix_work+seen*r.size+setup
    budget = 216*r.quota
    check(start+r.size <= budget, "prefix overdraft")
    chart = Screen(view, price, budget-start-r.size)
    used, certificate = 0, "-"
    try:
        roster, optimum, t = chart.solve([(r.all,)])
        witness = exchange(t,bit)
        check(r.price(witness) == optimum, "invalid returned topology")
        lines, roots = trace(roster)
        named = {exchange(tree,bit) for tree in expand(lines,roots,r.all)}
        check(len(named) == sum(v.count for v in roster) and witness in named, "lost winner")
        certificate = digest(named)
        used = r.size
    except Refusal:
        pass
    total = start+chart.meter.total()+used
    check(total <= budget, "follow-up overdraft")
    return (r.name,r.panel,prefix,limit,*log,bit,chart.meter.total(),total,"complete" if used else "refused",
            r.price(witness),encode(witness),certificate)


def run(root, out):
    report = []
    for group in ("synth","real"):
        for row in rows(root/group/"inputs.tsv"):
            r = Local(row)
            for args in (("PBGP",0),("P",3),("PBGP",3)):
                result = job(r,*args)
                print(*result[:16],flush=True)
                report.append(result)
    # Access to labels begins only after the last operation.
    truth = {z["region"]:z for z in rows(root/"u31-verification.tsv")}
    for r in report:
        z = truth[r[0]]
        check(r[15] >= int(z["optimum"]) and (r[14] == "refused" or
              (r[15] == int(z["optimum"]) and r[17] == z["sha256"])), "wrong follow-up")
    table(out/"u31-regraft.tsv",
          "region panel prefix scans paid before rounds offered priced added incumbent direction chart "
          "total status returned witness sha256",report)


if __name__ == "__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("root", type=Path)
    p.add_argument("out", type=Path)
    a = p.parse_args()
    run(a.root,a.out)
