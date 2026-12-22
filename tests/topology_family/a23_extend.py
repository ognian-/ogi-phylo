"""Exploratory continuation outside the forecast cohort with live mass reprioritization."""
from argparse import ArgumentParser
from pathlib import Path
from a19_binary import independent
from a19_repack import ARCHIVES, check, masks, records, table
from a19_repack_branch import CHILD, Queue, ledger
from a19_repack_rows import Bank
from a21_inputs import parents
from a23_inputs import predecessor
from a23_outer import CHUNKS, selected

LIMIT = 160
TRACE = "box piece path origin depth tests strict pivots before children after"
NAMES = "box piece path origin"


def start(root, prev):
    carry = {k: (v,k,0) for k,v in prev.items() if k not in parents(prev)}
    for j in range(CHUNKS):
        panel = selected(prev, j)
        for k in panel:
            del carry[k]
        for x, v in ledger(root, f"outer{j}").items():
            k = x if x in panel else (*x[:2], x[2].rsplit(".", 1)[0])
            check(k in panel and x not in carry and panel[k][0] <= v[0] and panel[k][1] <= v[1],
                  "unrecognized outer descendant")
            carry[x] = (v, k, int(k != x))
    return carry


def chunks(carry, j):
    return {k: carry[k] for k in sorted(carry, key=lambda x: (-carry[x][0][2], x))[j::CHUNKS]}


def run(root, data, j, fit):
    check(0 <= j < CHUNKS, "bad chunk")
    panel = chunks(start(root, predecessor(data)), j)
    bank = Bank(data)
    solver = None
    if fit:
        from a19_repack_fit import Fit
        solver = Fit(bank, "trees")
    wave = f"more{j}"
    q = Queue(bank, root, solver, wave)
    trace = []
    locked = set()
    for i in range(LIMIT):
        k = min(panel.keys()-locked, key=lambda x: (-panel[x][0][2], x))
        source, origin, depth = panel.pop(k)
        calls, start_pivots = q.calls.copy(), q.pivots
        children = q.refine(k, source)
        work = q.calls-calls
        check(not panel.keys() & children.keys(), "child collision")
        for child, v in children.items():
            check(source[0] <= v[0] and source[1] <= v[1], "weakened signs")
            if not fit:
                check(independent(bank.proof.n, *v[:2]) == v[2], "child count")
            if v[:2] == source[:2]:
                locked.add(child)
            panel[child] = (v, origin, depth+1)
        trace.append((*k, origin[2], depth, sum(work.values())-work["strict"], work["strict"],
                      q.pivots-start_pivots, source[2], len(children), sum(v[2] for v in children.values())))
        if (i+1)%16 == 0:
            print(wave, i+1, len(panel), q.pivots, "digits", len(str(sum(v[0][2] for v in panel.values()))), flush=True)
    if fit:
        q.out.close()
    else:
        check(next(q.log, None) is None, "foreign test")
        table(root/f"trace-{wave}.tsv", TRACE, trace)
        table(root/f"leaves-{wave}.tsv", CHILD, ((*k,m,c,masks(a),masks(b))
              for k, ((a,b,m,c),_,_) in sorted(panel.items())))
        table(root/f"source-{wave}.tsv", NAMES, ((*k, origin[2]) for k, (_,origin,_) in sorted(panel.items())))


if __name__ == "__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("work", type=Path)
    p.add_argument("chunk", type=int)
    p.add_argument("--data", type=Path, default=ARCHIVES)
    p.add_argument("--fit", action="store_true")
    args = p.parse_args()
    run(args.work, args.data, args.chunk, args.fit)
