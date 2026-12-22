"""A20.1 independent projection, price, old option and global-family audit."""
from argparse import ArgumentParser
from collections import Counter, defaultdict
from functools import lru_cache
import json
from pathlib import Path

from a19_chai import check, digest, read, result, table
from a19_chai_audit import compatible, decode, masks, matrix_trees, refinements, score
from a20_chai import A19, cases, floor, observe


def mix(v):
    mask = (1 << 64)-1
    v = (v ^ (v >> 30))*0xbf58476d1ce4e5b9 & mask
    v = (v ^ (v >> 27))*0x94d049bb133111eb & mask
    return v ^ (v >> 31)


def prices(cols, blocks):
    rows = [list(zip(*(cols[s-1] for s in b))) for b in blocks]
    counts = [len(set(v)) for v in rows]
    count = [0,0]
    pools = [[],[]]
    total = strict = 0
    high = []
    @lru_cache(maxsize=16384)
    def down(site, index):
        return len(set(zip(rows[index], cols[site-1]))) - counts[index]
    for i, donor in enumerate(blocks):
        if len(donor) < 2:
            continue
        for site in donor:
            single = floor(cols, (site,))
            up = counts[i]-1-floor(cols, set(donor)-{site})
            for j, receiver in enumerate(blocks):
                if site in receiver or len(receiver) >= 32:
                    continue
                total += 1
                lo = down(site, j)
                q = (i,j,site,single,up,lo)
                if lo > up:
                    strict += 1
                    if not high:
                        high.append(q)
                if lo == up:
                    group = int(up > single)
                    count[group] += 1
                    m = count[group]
                    k = mix(m+1000000007*group) % m
                    if m <= 128:
                        pools[group].append(q)
                    elif k < 128:
                        pools[group][k] = q
    selected = high + [g[i] for i in range(128) for g in pools if i < len(g)]
    return total, strict, sum(count), count[1], selected


def project(cols, sites):
    labels = defaultdict(int)
    n = len(cols[0])-1
    observed = [cols[s-1] for s in sites]
    root = tuple(row[-1] for row in observed)
    for i, r in enumerate(zip(*observed)):
        labels[r] |= (1 << i) if i < n else 0
    alphabet = [set(t) for t in observed]
    edges = [(x,y) for x in labels for j, c in enumerate(alphabet) for q in c if q > x[j]
             and (y := x[:j]+(q,)+x[j+1:]) in labels]
    bridges = masks(edges, labels, root, n)
    if bridges is None:
        return None, []
    if len(labels) > 16:
        return bridges, []
    target = matrix_trees(list(labels), edges)
    if target > 1024:
        return bridges, []
    # Enumerate by deletion. A disconnected partial graph has no spanning subtree.
    opts = []
    def visit(g, start):
        cuts = masks(g, labels, root, n)
        if cuts is None:
            return
        if len(g) == len(labels)-1:
            opts.append(cuts)
        else:
            for j in range(start,len(g)):
                visit(g[:j]+g[j+1:],j)
    visit(edges, 0)
    check(target == len(opts), "incomplete option census")
    return bridges, opts


def reduce(active, known, forbidden, live, families):
    force = set(known)
    for b in active:
        mandatory, options = families[b]
        if mandatory is None or not compatible(mandatory, force) or forbidden & mandatory:
            return None
        force.update(mandatory)
        if options and b not in live:
            live[b] = Counter(options)
    raw = set(force)
    pairs = sum(len(families[b][1]) for b in active) <= 128
    while True:
        old = len(force), sum(len(x) for x in live.values())
        for b in live:
            feasible = Counter()
            for item, k in live[b].items():
                if item & forbidden or not compatible(item,force):
                    continue
                if pairs and any(not any(compatible(item,y) for y in group) for h,group in live.items() if h!=b):
                    continue
                feasible[item] = k
            live[b] = feasible
            if not feasible:
                return None
            force.update(frozenset.intersection(*feasible))
        if old == (len(force),sum(len(x) for x in live.values())):
            return force, live, raw


def globally_required(data, d, names):
    f = data/("larch3-A3-B3.xtFmemtF/run/baseline/d7/dag.json" if d == "d7"
              else f"larch3-A2-B2.lyA46Qke/baseline/{d}/dag.json")
    dag = json.loads(f.read_text())
    check(dag["mask_order"] == names and dag["complete"], "wrong family ranks")
    spans, cuts = [], []
    for node in dag["nodes"]:
        if "taxon" in node:
            spans.append(1 << names.index(node["taxon"]))
            cuts.append(set())
        else:
            choices = node["choices"]
            scope, = {spans[i] | spans[j] for i,j in choices}
            spans.append(scope)
            cuts.append({scope} | set.intersection(*(cuts[i] | cuts[j] for i,j in choices)))
    return cuts[dag["root"]] - {(1 << len(names))-1}


def audit_case(data, out, case, cache):
    name, src, blocks, required, ban = case
    root = out/name
    v = result(root)
    if src not in cache:
        cache[src] = observe(src)
    names, cols, _, pins = cache[src]
    check(v["source_sha256"] == digest(src) and v["specification_sha256"] == digest(out/f"{name}.tsv") and
          (v["reference_sha256"],v["observations_sha256"]) == pins and names == v["mask_order"] and
          v["conditional"] and not v["global_coverage"] and v["supports"] == len(blocks), "input scope")
    k = (src,tuple(blocks))
    if k not in cache:
        cache[k] = prices(cols,blocks)
    total,strict,equal,multi,selected = cache[k]
    check((total,strict,equal,multi,len(selected)) == tuple(v[h] for h in
          "exchanges strict equal above_singleton trials".split()), "price scan")
    seen_cuts = defaultdict(set)
    for r in read(root/"pivot-cuts.tsv"):
        seen_cuts[int(r["trial"])].add(int(r["mask"],16))
    seen = defaultdict(Counter)
    kept = defaultdict(Counter)
    for r in read(root/"pivot-options.tsv"):
        index = int(r["trial"])
        x = int(r["block"]),decode(r["clades"])
        seen[index][x] += 1
        if int(r["kept"]):
            kept[index][x] += 1
    families = cache.setdefault(("projections",src),{})
    groups = list(map(frozenset,blocks))
    for b in groups:
        if b not in families:
            families[b] = project(cols,sorted(b))
    plain = set(required)
    for b in groups:
        bridges,_ = families[b]
        if bridges:
            plain.update(bridges)
    new = set()
    physical = None
    if len(names) <= 6:
        seq = ["".join("ACGT"[q.bit_length()-1] for q in col) for col in zip(*cols)]
        physical = {t:tuple(score(tuple(x[j:j+1] for x in seq[:-1]),seq[-1][j:j+1],t)
                            for j in range(len(cols))) for t in refinements(len(names),frozenset())}
    matches = contradictions = extra = killed = 0
    policies = []
    for i,(query,r) in enumerate(zip(selected,read(root/"pivot-scan.tsv"),strict=True)):
        r = {k:int(v) for k,v in r.items()}
        a,b,s,single,up,low = query
        check((i,*query) == tuple(r[x] for x in "trial donor receiver site single upper lower".split()), "query")
        old = [groups[a],groups[b]]
        outcome = reduce(old,required,ban,{},families)
        status = 1 if outcome is None else 2 if low > up else 0
        if not status:
            before, live, _ = outcome
            original = Counter({(j,t):q for j in (a,b) for t,q in live.get(groups[j],{}).items()})
            check(original == seen[i] and len(before) == r["prior_cuts"] and
                  sum(original.values()) == r["prior_options"], f"{name} {i} old alternatives")
            gained = [old[0]-{s}, old[1]|{s}]
            for g in gained:
                if g not in families:
                    families[g] = project(cols,sorted(g))
            check(sum(len(families[g][0] or ()) for g in gained) == r["raw_bridges"], "raw bridges")
            after = reduce(set(old+gained),before,ban,live,families)
            if after is None:
                status = 3
            else:
                final, survivors, raw = after
                check(raw-before <= final-before and len(raw-before) == r["extra_bridges"] and
                      final-before == seen_cuts[i] and len(seen_cuts[i]) == r["added"], "gains")
                short = Counter({(j,t):q for j in (a,b) for t,q in survivors.get(groups[j],{}).items()})
                check(short == kept[i] and sum((original-short).values()) == r["excluded"], "wrong exclusions")
                new.update(final-before)
                extra += len(final-before)
                killed += r["excluded"]
        check(status == r["contradiction"], f"{name} {i} contradiction")
        contradictions += bool(status)
        if status != 1:
            policies.append((bool(status),r["added"],r["excluded"],-i))
        if physical is not None:
            for t, scores in physical.items():
                if not required<=t or t & ban:
                    continue
                if all(sum(scores[u-1] for u in g) == floor(cols,g) for g in old):
                    matches += 1
                    check(not status and seen_cuts[i]<=t and scores[s-1]==up, "lost a physical realization")
    check(v.get("preferred_trial",-1) == (-max(policies)[3] if policies else -1), "native ranking")
    if name[:2] in {"d7","d8","d9"}:
        check(new<=globally_required(data,name[:2],names), "unconfirmed global cut")
    return [name,total,equal,multi,strict,len(selected),contradictions,extra,len(new),len(new-plain),
            killed,matches]


def run(data,out,panels=None):
    rows, cache = [], {}
    for case in (cases(data,out) if panels is None else panels):
        rows.append(audit_case(data,out,case,cache))
        print(*rows[-1],flush=True)
        table(out/"chai-results.tsv","case exchanges equal above_single strict trials contradictions gains "
              "distinct beyond_bridges exclusions physical_trials",rows)


if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    cli.add_argument("data", type=Path)
    cli.add_argument("out", type=Path)
    args = cli.parse_args()
    run(args.data,args.out)
