"""Rebranch using the effective candidate count of each region, retaining its physical signs."""
from argparse import ArgumentParser
from pathlib import Path
from a19_binary import independent
from a19_repack import ARCHIVES, check, masks, records, table
from a19_repack_branch import CHILD, Queue, ledger
from a19_repack_rows import Bank
from a20_allpairs import key
from a21_inputs import parents
from a22_search import first
from a23_extend import NAMES
from a23_inputs import predecessor
from a23_outer import CHUNKS
from a23_overlay import OLD, inherited, old_filters, read_polynomials, restrict
from a23_filter import CELLS

LIMIT = 128
MAP = "box piece path origin child filter effective"
HISTORY = "box piece path trials strict pivots size before cells raw after"
STAGE = "roots raw live explicit effective needed"


def overlays(root, data):
    old = old_filters(data)[1]
    new = read_polynomials(root/"panel-filter.tsv")
    check(not old.keys() & new.keys(), "ambiguous filter key")
    return old | new


def save(root, name, pool):
    table(root/f"leaves-{name}.tsv", CHILD,
          ((*k,v[2],v[3],masks(v[0]),masks(v[1])) for k,(v,*_) in sorted(pool.items())))
    table(root/f"origins-{name}.tsv", MAP,
          ((*k,origin[2],child[2] if child else "-",label[2] if label else "-",size)
           for k,(_,origin,child,label,size) in sorted(pool.items())))


def load(root, name):
    cells = ledger(root, name)
    pool = {}
    for r in records(root/f"origins-{name}.tsv", MAP.split()):
        k = key(r)
        def address(tag):
            return (*k[:2],r[tag]) if r[tag] != "-" else None
        check(k not in pool and 0 <= int(r["effective"]) <= cells[k][2], "invalid effective address")
        pool[k] = cells[k], address("origin"), address("child"), address("filter"), int(r["effective"])
    check(pool.keys() == cells.keys(), "missing effective address")
    return pool


def prepare(root, data):
    prev = predecessor(data)
    focus = first(ledger(root,14),prev)
    filters = overlays(root,data)
    cells = {}
    def insert(k, v, origin, child, label, size):
        check(k not in cells and 0 <= size <= v[2], "duplicate or invalid cell")
        if size == v[2]:
            label = None
        if size:
            check(not label or label in filters, "missing predicate")
            cells[k] = v, origin, child, label, size
    costs = {key(r): int(r["mass"]) for r in records(root/"panel-effective.tsv", CELLS.split())}
    check(costs.keys() == {x for group in focus.values() for x in group}, "missing focus addresses")
    for k, group in focus.items():
        check(inherited(k) is None, "forecast on inherited domain")
        for x,v in group.items():
            insert(x, v, k, x, k, costs[x])
    cached = {key(r): int(r["mass"]) for r in records(root/"prior-effective.tsv", OLD.split())}
    for j in range(CHUNKS):
        other = ledger(root,f"more{j}")
        origins = {key(r): (*key(r)[:2], r["origin"]) for r in records(root/f"source-more{j}.tsv", NAMES.split())}
        check(other.keys() == origins.keys(), "missing source")
        for x,v in other.items():
            k = origins[x]
            check(k not in focus and prev[k][0] <= v[0] and prev[k][1] <= v[1], "weakened signs")
            label = inherited(k)
            if x in cached and v == prev[x]:
                size = cached[x]
            else:
                size = restrict(v, filters.get(label))
            insert(x, v, k, None, label, size)
    save(root, "active", cells)
    print("prepared",len(cells),sum(bool(v[-2]) for v in cells.values()),flush=True)


def split(root, data, chunk, fit):
    check(0 <= chunk < CHUNKS, "bad slice")
    filters = overlays(root, data)
    all_cells = load(root, "active")
    order = sorted(all_cells, key=lambda x: (-all_cells[x][-1],x))[chunk::CHUNKS]
    pool = {k:all_cells[k] for k in order}
    bank = Bank(data)
    solver = None
    if fit:
        from a19_repack_fit import Fit
        solver = Fit(bank,"trees")
    name = f"priority{chunk}"
    q = Queue(bank, root, solver, name)
    history = []
    locked = set()
    for i in range(LIMIT):
        k = min(pool.keys()-locked, key=lambda x:(-pool[x][-1],x))
        v, origin, child, label, before = pool.pop(k)
        calls, start = q.calls.copy(), q.pivots
        group = q.refine(k, v)
        work = q.calls-calls
        check(not pool.keys() & group.keys(), "address collision")
        total = raw = kept = 0
        for x, sub in group.items():
            check(v[0] <= sub[0] and v[1] <= sub[1], "missing prior signs")
            if not fit:
                check(independent(bank.proof.n,*sub[:2]) == sub[2], "independent recount")
            size = restrict(sub, filters[label] if label else None)
            raw += sub[2]
            if size:
                kept += 1
                total += size
                if size == before:
                    locked.add(x)
                pool[x] = sub, origin, child, label if size < sub[2] else None, size
        check(total <= before, "larger active set")
        history.append((*k, sum(work.values())-work["strict"], work["strict"], q.pivots-start,
                        v[2],before,kept,raw,total))
        if (i+1)%16 == 0:
            print(name, i+1, len(pool), q.pivots, "digits", len(str(sum(v[-1] for v in pool.values()))),flush=True)
    if fit:
        q.out.close()
    else:
        check(next(q.log,None) is None, "foreign test")
        table(root/f"trace-{name}.tsv", HISTORY, history)
        save(root, name, pool)


if __name__ == "__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("work",type=Path)
    p.add_argument("chunk",nargs="?",type=int)
    p.add_argument("--data",type=Path,default=ARCHIVES)
    p.add_argument("--fit",action="store_true")
    args = p.parse_args()
    if args.chunk is None:
        prepare(args.work, args.data)
    else:
        split(args.work,args.data,args.chunk,args.fit)
