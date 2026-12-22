"""Direct tests of the C++ retain-splits optimizer and wire format."""
from argparse import ArgumentParser
from collections import defaultdict
from pathlib import Path
from random import Random
from subprocess import run
from tempfile import TemporaryDirectory
from types import SimpleNamespace

from a13_response_junction import Fitch
from a15_founder import check, table
from a15_founder_native import read
from t18_grade import check_trace
from t18_policy import CAP, decode, price, read_group, viable
from t18_reserve import PANELS, GROUPS, K, bind, minimum
from t18_small import cost, families
from t18_walk import Alignment


def packet(e, active, available, k, cap=CAP):
    check(not active & available, "duplicated active rule")
    spans = list(e.tips) + sorted({m for m, _ in active | available} |
                                 {v for _, ab in active | available for v in ab if v not in e.tips} |
                                 {e.full})
    check(spans[:e.n] == [1 << i for i in range(e.n)], "tip order")
    index = {x: j for j, x in enumerate(spans)}
    seq = [format(e.fitch.leaves[m], "x") for m in [0]+spans[:e.n]]
    rules = sorted(active | available)
    first = f"{e.n} {len(seq[0])} {len(spans)} {len(rules)} {k} {cap}"
    masks = [format(m, "x") for m in spans[e.n:]]
    entries = [f"{index[m]} {index[a]} {index[b]} {int(r in available)}"
               for r in rules for m, (a, b) in [r]]
    return "\n".join([first, *seq, *masks, *entries])+"\n", rules


def witness(e, rec, rules, active, k):
    check(rec["status"] == "ok", "stopped or infeasible")
    q = list(map(int, rec["trace"].split(",")))
    check(len(q) == len(set(q)) == e.n-1 and min(q) >= 0 and max(q) < len(rules),
          "invalid trace")
    tree = frozenset(rules[i] for i in q)
    live, held = dict(e.fitch.leaves), tree-active
    value = 0
    for m, (a,b) in sorted(tree):
        check(a in live and b in live and a < b and not a & b and m == a|b and m not in live,
              "unrealizable trace")
        live[m], delta = e.fitch.join(live.pop(a), live.pop(b))
        value += delta
    check(set(live) == {0, e.full}, "incomplete traceback")
    value += e.fitch.join(live[0], live[e.full])[1]
    check((int(rec["price"]), int(rec["reserved"])) == (value, len(held))
          and len(held) <= k, "mispriced traceback")
    return tree, held


def batch(tool, out, tag, tasks):
    out.mkdir(exist_ok=True, parents=True)
    source = out / (tag+".in")
    target = out / (tag+".tsv")
    text = "retain-v1 " + str(len(tasks)) + "\n"
    packets = [packet(*t) for t in tasks]
    source.write_text(text+"".join(x[0] for x in packets))
    if target.exists():
        target.unlink()
    run([tool, "retain-splits", source, target], check=True)
    records = read(target)
    check([int(r["job"]) for r in records] == list(range(len(tasks))), "incomplete batch")
    result = []
    for rec, (_, rules), (e, active, _, k, *_) in zip(records, packets, tasks, strict=True):
        if rec["status"] == "ok":
            tree, held = witness(e, rec, rules, active, k)
        else:
            check(all(rec[k] == "-" for k in ("price", "reserved", "trace")), "partial witness")
            tree = held = None
        result.append((rec, tree, held))
    return result


def tiny(tool, out):
    rng = Random(35000)
    trees = families(31)
    expected, tasks = [], []
    for _ in range(32):
        cols = [[rng.randrange(4) for _ in range(6)] for i in range(12)]
        f = Fitch([[1 << v for v in col] for col in cols])
        e = SimpleNamespace(n=5, full=31, fitch=f,
                            tips={m: SimpleNamespace(profile=p) for m,p in f.leaves.items() if m})
        labels = {t: cost(t, cols) for t in trees}
        active = rng.choice(trees)
        bank = frozenset.union(*rng.sample(trees, 12))-active
        for k in range(5):
            best = min((score, len(t-active)) for t, score in labels.items()
                       if t <= active | bank and len(t-active) <= k)
            tasks.append((e, active, bank, k))
            expected.append((*best, labels[active], labels))
        for i in range(len(bank)+1):
            rng.sample(sorted(bank), i)  # advance the T18 random stream
    records = batch(tool, out, "tiny", tasks)
    gains = 0
    for (r, tree, held), (v, size, base, labels), task in zip(records, expected, tasks, strict=True):
        check((int(r["price"]), len(held)) == (v, size) and labels[tree] == v, "Sankoff mismatch")
        x, y, selected, products = minimum(*task)
        check((x,y,selected,products) == (v,size,held,int(r["products"])), "Pareto mismatch")
        gains += v < base
    check(gains == 56, "changed T18 controls")
    dead = batch(tool, out, "stops", [(e,active,bank,2,0), (e,frozenset(),active,0),
                                      (e,frozenset(),active,4)])
    check([r["status"] for r,_,_ in dead] == ["stopped","empty","ok"], "bad stop handling")
    valid = ("retain-v1 1\n2 1 3 1 0 1\n1\n2\n4\n3\n2 0 1 0\n")
    src = out / "malformed.in"
    for i, bad in enumerate((valid+"extra", valid.replace("2 0 1 0", "2 0 0 0"),
                              valid.replace("2 0 1 0", "2 0 1 2"),
                              valid.replace("4\n3", "4\n7"), valid.replace("4\n3", "a\n3"),
                              valid.replace("3 1 0 1", "3 2 0 1")+"2 0 1 0\n")):
        src.write_text(bad)
        path = out / f"malformed-{i}.tsv"
        if path.exists():
            path.unlink()
        check(run([tool, "retain-splits", src, path]).returncode != 0 and not path.exists(),
              "accepted malformed input")
    print("160 exhaustive budgets, 56 strict. Six corrupt inputs and three stop controls passed.")


def regression(tool, root, out, publish):
    old = root / "larch3-A18-B18.gDtsiCTc/reserve"
    bind(old)
    pre, future = read(old/"prefix.tsv"), read(old/"future.tsv")
    prior = {(r["panel"],int(r["group"])): r for r in read(old/"choices.tsv") if r["arm"] == "reserve"}
    truth = {(r["panel"],int(r["group"])): r for r in read(old/"graded.tsv") if r["arm"] == "reserve"}
    tests = []
    for panel in PANELS:
        e = Alignment(root,panel)
        verify = defaultdict(set)
        tasks = []
        for g in range(GROUPS):
            def group(x):
                return x["panel"] == panel and int(x["group"]) == g
            prev = list(filter(group,pre))
            frames = read_group(e,prev)
            now = frozenset.union(*frames[-1][:3])
            past = frozenset.union(*(tree for fr in frames for tree in fr))
            nexts = check_trace(e,prev,list(filter(group,future)),verify)
            late = frozenset.union(*(nexts[12,d] for d in range(3)))
            tasks.extend((e,m,past-m,K) for m in (now,late))
        result = batch(tool,out,panel,tasks)
        for g in range(GROUPS):
            before, after = tasks[2*g][1], tasks[2*g+1][1]
            first, final = result[2*g:2*g+2]
            for i, (r,t,s) in enumerate((first,final)):
                x,y,choice,charge = minimum(*tasks[2*g+i])
                check((x,y,choice,charge) == (int(r["price"]),len(s),s,int(r["products"])),
                      "independent Pareto mismatch")
                verify[x].add(frozenset(m for m,_ in t if m != e.full))
            a,b = prior[panel,g], truth[panel,g]
            held = first[2]
            fill = decode(e,bytes.fromhex(a["payload"]))
            check(len(fill)==K and held <= fill and len(held)==int(a["reserved"]), "reservation changed")
            check(int(first[0]["price"]) == int(a["target"]) and
                  int(final[0]["price"]) == int(b["oracle"]), "wrong native minimum")
            replay = price(e,viable(e,after|fill))
            check(replay[:2] == (int(b["price"]),int(b["count"])), "T18 replay")
            base = price(e,after)[0]
            tests.append([panel,g,int(first[0]["price"]),len(held),base,
                          int(final[0]["price"]),int(final[0]["reserved"]),replay[0],replay[1],
                          *[sum(int(r[0][q]) for r in (first,final)) for q in
                            ("products","joins","work")], max(int(r[0]["peak"]) for r in (first,final))])
        e.verify(verify)
    check(len(tests)==35 and sum(r[4]-r[7] for r in tests)==13 and all(r[7]==r[5] for r in tests),
          "T18 regression")
    table(publish/"t19-native.tsv",
          "panel group price used base oracle required replay winners products joins work peak", tests)


if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    cli.add_argument("--quick",action="store_true")
    cli.add_argument("tool",type=Path)
    for x in ("source","out","publish"):
        cli.add_argument(x,type=Path,nargs="?")
    opt = cli.parse_args()
    if opt.quick:
        with TemporaryDirectory() as work:
            tiny(opt.tool,Path(work))
    elif all((opt.source,opt.out,opt.publish)):
        tiny(opt.tool,opt.out)
        regression(opt.tool,opt.source,opt.out,opt.publish)
    else:
        cli.error("supply --quick or all three paths")
