"""Predicate-directed minimization and checkable examples for S31.

Always keep the UA. A local reduction deletes a tip, removes one *copy*
of a column, divides all multiplicities by their gcd, or merges two symbols
at one site. Exhaustion of the resulting
edit neighborhood alone can never justify global minimality.
"""
from argparse import ArgumentParser
from collections import Counter
from functools import lru_cache
from math import gcd
from itertools import combinations
from pathlib import Path
from tempfile import TemporaryDirectory

from optimal import check
from s31_census import LAYERS, KINDS, NAMES, save
from s31_census_core import DNA, World, columns, condition
from s31_census_walk import records
from s31_min_guard import EXTRA, tip_floor

STEPS = ("case step how n sites colors ua tips optimum count components pooled strict "
         "examined preserving")
TRIALS = "case step operation n sites colors row_class maintains"
RESULT = "case event bound rows n sites colors complete_to evidence optimum count ua tips"
CERT = "event bound rows n sites colors tip_floor complete_to evidence source optimum count ua tips"


@lru_cache(maxsize=7)
def world(n):
    return World(n)


def key(rows):
    a = [len(set(c)) for c in zip(*rows, strict=True)]
    return len(rows)-1, len(a), max(a), sum(a), rows


def edits(rows):
    """All coordinates are relative to the current (UA, tip 1, ...) rows."""
    n,w,*_ = key(rows)
    if n > 2:
        for i in range(1,len(rows)):
            yield f"tip/{i}", rows[:i]+rows[i+1:]
    if w > 1:
        for j in range(w):
            yield f"site/{j+1}", tuple(x[:j]+x[j+1:] for x in rows)
    cols = columns(rows)
    groups = Counter(cols)
    factor = gcd(*groups.values())
    if factor > 1:
        counts = Counter()
        kept = []
        for j,c in enumerate(cols):
            counts[c] += 1
            if counts[c] <= groups[c] // factor:
                kept.append(j)
        yield f"divide-all/{factor}", tuple("".join(x[j] for j in kept) for x in rows)
    for j,c in enumerate(zip(*rows, strict=True)):
        for a,b in combinations(sorted(set(c)), 2):
            yield (f"merge/{j+1}/{b}/{a}",
                   tuple(x[:j]+(a if x[j] == b else x[j])+x[j+1:] for x in rows))


def coverage(n, k):
    return max(hi for t,alphabet,lo,hi in LAYERS if n == t and k <= alphabet)


def classify(event, bound, guard, rows, first):
    n,w,colors,*_ = key(rows)
    c = coverage(n,bound)
    pick = first.get((event,bound,guard))
    exact = pick and (n,w,colors) == tuple(int(pick[s]) for s in ("n","sites","actual"))
    # A shorter-width exclusion up to the requested bound, and at
    # the attaining width a complete search for every smaller alphabet.
    complete = w <= c+1 and (colors<=2 or w <= coverage(n,colors-1))
    if n == tip_floor(event,guard) and complete and exact:
        return c, "certified"
    return c, "local"


def find(dest, cases, first):
    trace, tested, output = [], [], []
    for label, event, bound, guard, initial in cases:
        step, how, rows = 0, "input", initial
        while True:
            n,w,colors,*_ = key(rows)
            check(n in range(3,8) and w*n < 127 and colors <= bound, "case outside census scope")
            check(guard == "all" or condition(rows) == guard, "wrong initial row relation")
            best, good, traps, parts, _, _, mixed, events = world(n).from_rows(rows)
            check(event in events, "failed initial predicate: "+label)
            allowed = []
            j = 0
            for j,(op,trial) in enumerate(edits(rows), 1):
                m,s,k,*_ = key(trial)
                # n<=2 has a unique topology and none of our failures.
                ok = (m > 2 and (guard == "all" or condition(trial) == guard)
                      and event in world(m).from_rows(trial)[-1])
                tested.append((label,step,op,m,s,k,condition(trial),int(ok)))
                if ok:
                    allowed.append((key(trial),op,trial))
            trace.append((label,step,how,n,w,colors,rows[0],",".join(rows[1:]),best,good.bit_count(),
                          parts,mixed,traps.bit_count(),j,len(allowed)))
            if not allowed:
                break
            _, how, rows = min(allowed)
            step += 1
        limit, claim = classify(event, bound, guard, rows, first)
        output.append((label,event,bound,guard,n,w,colors,limit,claim,best,good.bit_count(),
                       rows[0],",".join(rows[1:])))
    save(dest/"s31-min-results.tsv",RESULT,output)
    save(dest/"s31-min-steps.tsv",STEPS,trace)
    save(dest/"s31-min-edits.tsv",TRIALS,tested)


def names(row):
    return (row["ua"], *row["tips"].split(","))


def noisy(rows):
    """Duplicate every site and append a singleton and an all-UA column."""
    return tuple("".join(v+v for v in x)+("C" if i==1 else "A")+"A" for i,x in enumerate(rows))


def cases(first):
    for event,k,guard in (("clades",4,"all"),("islands",4,"all"),("pooled",4,"all"),
                          ("unique_trap",4,"all"),("pairs",2,"all"),("combined",2,"distinct"),
                          ("two_rules",2,"distinct")):
        yield event,event,k,guard,noisy(names(first[event,k,guard]))
    # A binary minimum cannot acquire a third color under our allowed edits.
    # This is deliberately locally minimal at the looser DNA bound.
    yield "local","unique_trap",4,"all",names(first["unique_trap",2,"all"])
    # A redundant physical tip with a pairing marker. A violating NNI
    # cannot retain the optimum after restriction if it breaks the pair.
    rows = names(first["unique_trap",4,"all"])
    expanded = tuple(s+("C" if i == 1 else "A") for i,s in enumerate(rows))
    yield "copy","unique_trap",4,"all",(*expanded, expanded[1])
    yield "replicated","unique_trap",4,"both",tuple(x+x for x in EXTRA)


def run(root, custom=None, output=None):
    rows = records(root/"s31-census-first.tsv")
    first = {(a["event"], int(a["bound"]), a["rows"]):a for a in rows}
    for bound in (3,4):
        # The regular all-row layers at n=6 stop at width three for
        # multi-state columns. A separate restricted witness attains four.
        first["unique_trap",bound,"both"] = dict(n=6,sites=4,actual=3,price=8,wins=1,
                                                ua=EXTRA[0],tips=",".join(EXTRA[1:]))
    if custom:
        event, bound, guard, ua, tips, dest = custom
        check(all(set(x)<=set(DNA) for x in [ua,*tips]), "unknown letter")
        dest.mkdir()
        find(dest,[("custom",event,bound,guard,(ua,*tips))],first)
        return
    output = output or root
    find(output,cases(first),first)
    certs = []
    for (event,k,kind),r in first.items():
        n,w,colors,*_ = key(names(r))
        limit, evidence = classify(event,k,kind,names(r),first)
        check(evidence=="certified", "missing lower bound")
        certs.append((event,k,kind,n,w,colors,tip_floor(event,kind),limit,evidence,
                      "extra" if names(r)==EXTRA else "census",r["price"],r["wins"],r["ua"],r["tips"]))
    save(output/"s31-min-claims.tsv",CERT,certs)



if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    cli.add_argument("census", type=Path)
    cli.add_argument("--event", choices=NAMES)
    cli.add_argument("--bound", type=int, choices=(2,3,4), default=4)
    cli.add_argument("--rows", choices=KINDS, default="all")
    cli.add_argument("--ua")
    cli.add_argument("--tips", nargs="+")
    cli.add_argument("--dest", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    choice = (args.event, args.bound, args.rows, args.ua, args.tips, args.dest)
    if any((args.event,args.ua,args.tips,args.dest)) and not all(choice):
        cli.error("supply --event --ua --tips --dest together")
    if args.check:
        if args.event:
            cli.error("custom minimization and published receipt verification are separate")
        with TemporaryDirectory() as work:
            dest = Path(work)
            run(args.census, output=dest)
            for f in dest.iterdir():
                check(f.read_bytes()==(args.census/f.name).read_bytes(), "changed reduction")
    else:
        run(args.census, choice if args.event else None)
