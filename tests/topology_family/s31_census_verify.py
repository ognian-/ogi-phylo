"""Independent census totals, literal Sankoff witnesses and profile-free checks."""
from argparse import ArgumentParser
from collections import Counter, defaultdict
from functools import cache
from itertools import combinations
import json
from math import comb, factorial, gcd, prod
from pathlib import Path
from tempfile import TemporaryDirectory

from optimal import brute, check
from s31_census import LAYERS, NAMES, STATS, save
from s31_census_core import condition, links, price, trees
from s31_census_walk import (PLANTS, PILOTS, SAMPLES, assert_lock, held, planted, records,
                             shuffle, shift)
from s31_min import names
from s31_min_guard import EXTRA, tip_floor
from u29_region import encode, pair


@cache
def classes(n):
    """Integer partitions and conjugacy class sizes."""
    def generate(m, lo):
        if not m:
            yield ()
        for i in range(lo,m+1):
            for rest in generate(m-i,i):
                yield (i,*rest)
    def orbit(part):
        denominator = prod(k**b*factorial(b) for k,b in Counter(part).items())
        return factorial(n)//denominator
    return tuple((part,orbit(part)) for part in generate(n,1))


@cache
def fixed(cycles, k, power=1):
    """Partitions of the tips plus the UA fixed by a power of a tip permutation.

    Renaming symbols by a permutation h, an l-cycle can start at any
    fixed point of h^l. Average over h; this also handles unused labels.
    """
    s = 0
    for alphabet, weight in classes(k):
        count = weight
        for size in (1,*cycles):
            g = gcd(size,power)
            count *= sum(z for z in alphabet if size//g % z == 0)**g
        s += count
    check(s % factorial(k) == 0, "color action")
    return s//factorial(k)


@cache
def burnside(n, k, w, distinct):
    total = 0
    for cycles, multiplicity in classes(n):
        h = [1]
        for j in range(1,w+1):
            numerator = sum(h[j-r]*fixed(cycles,k,r)
                            for r in range(1,j+1))
            check(numerator % j == 0, "cycle index")
            h.append(numerator//j)
        # A fixed multiset decomposes uniquely into a fixed set of
        # odd-multiplicity columns and twice another fixed multiset.
        if distinct:
            subsets = [1]
            for j in range(1,w+1):
                subsets.append(h[j]-sum(h[i]*subsets[j-2*i] for i in range(1,j//2+1)))
            total += multiplicity*subsets[-1]
        else:
            total += multiplicity*h[-1]
    check(total % factorial(n) == 0, "tip action")
    return total//factorial(n)


@cache
def stirling(n, k):
    if k < 0 or k > n:
        return 0
    if not n:
        return 1
    return stirling(n-1,k-1)+k*stirling(n-1,k)


def patterns(n,k):
    total = sum(stirling(n+1,i) for i in range(1,k+1))
    # Every singleton except at most one block. Choose the unique
    # nonsingleton if present, or count the discrete partition once.
    inert = int(n+1 <= k)+sum(comb(n+1,u) for u in range(2,n+2) if n+2-u <= k)
    return total, inert


@cache
def distinct_rows(n,k,w):
    total = comb(patterns(n,k)[0]+w-1,w)
    return total-sum(stirling(n+1,r+1)*distinct_rows(r,k,w) for r in range(n))


def verify_totals(src, dest):
    summary = records(src/"s31-census-summary.tsv")
    orbits = {(int(r["n"]),int(r["bound"]),int(r["sites"])):r
              for r in records(src/"s31-census-orbits.tsv")}
    grouped = defaultdict(list)
    for r in summary:
        grouped[int(r["n"]),int(r["bound"]),int(r["sites"])].append(r)
    totals,seen = [],set()
    for n, bound, lo, hi in LAYERS:
        for w in range(lo,hi+1):
            key = n,bound,w
            check(key not in seen and key in orbits, "missing or repeated layer")
            seen.add(key)
            batch = grouped[key]
            for k in range(2,bound+1):
                group = [r for r in batch if int(r["actual"]) <= k]
                canonical = [r for r in group if r["measure"] == "canonical"]
                expanded = [r for r in group if r["measure"] == "named"]
                def sum_rows(rows, field="instances"):
                    return sum(int(a[field]) for a in rows)
                N,I = patterns(n,k)
                A = N-I
                ncanon, nnamed = sum_rows(canonical), sum_rows(expanded)
                check(ncanon == burnside(n,k,w,False) and nnamed == comb(N+w-1,w), "orbit totals")
                check(sum_rows(r for r in canonical if r["repeated"]=="0") == burnside(n,k,w,True)
                      and sum_rows(r for r in expanded if r["repeated"]=="0") == comb(N,w),
                      "wrong multiplicity")
                for a in range(w+1):
                    check(sum_rows(r for r in expanded if int(r["active"])==a) ==
                          comb(A+a-1,a)*comb(I+w-a-1,w-a), "wrong informative count")
                U = distinct_rows(n,k,w)
                V = n*distinct_rows(n-1,k,w)
                D = sum(stirling(n,r)*distinct_rows(r,k,w) for r in range(n))
                for label,num in zip(("distinct","ancestor","twins","both"),(U,V,D,nnamed-U-V-D)):
                    check(sum_rows(r for r in expanded if r["relation"]==label) == num, "row classes")
                if k == bound:
                    z = orbits[key]
                    check([int(z[h]) for h in ("patterns","active_patterns","orbits","named","fixed_sum")]
                          == [N,A,ncanon,nnamed,ncanon*factorial(n)], "bad layer receipt")
                for tag, pool in (("canonical",canonical), ("named",expanded)):
                    for kept, rows in (("all",pool),("active",[r for r in pool if int(r["active"])==w])):
                        v = {field:sum_rows(rows,field) for field in STATS}
                        check(v["admitted"]-v["optimal_trees"]==v["mispriced"]
                              and v["connected_pool"]+v["combined"] == v["pooled"]
                              and v["two_rules"]<=v["pairs"]<=v["pooled"]<=v["clades"]<=v["tie"],
                              "wrong implication")
                        totals.append((n,k,w,tag,kept,*(v[h] for h in STATS)))
                        if (n,k,w,tag,kept) == (5,4,2,"named","active"):
                            check((v["instances"],v["pooled"],v["combined"],v["islands"]) ==
                                  (10585,1335,60,60), "pilot mismatch")
    check(set(grouped) == set(orbits) == seen, "unused layers")
    save(dest/"s31-census-totals.tsv","n alphabet sites measure columns "+" ".join(STATS), totals)
    print("verified independent tip and color actions, active sites, row classes and repeated columns",
          len(seen), "layers", flush=True)


def decode_set(n, key):
    """Rebuild the topology from the full set of its internal clades."""
    full = (1 << n)-1
    bank = {1 << i:(1 << i,) for i in range(n)}
    for mask in sorted(key):
        a,b = sorted(i for i in bank if i & mask == i)
        bank[mask] = pair(bank.pop(a),bank.pop(b))
        check(bank[mask][0]==mask, "bad resolution")
    check(list(bank)==[full], "missing children")
    return bank[full]


def decode(raw, mask):
    tree = decode_set(mask.bit_count(), map(int,raw.split(",")))
    check(tree[0]==mask and encode(tree)==raw, "noncanonical tree")
    return tree


def features(t):
    if len(t)==1:
        return ()
    return tuple(sorted(((t[1][0],t[2][0]),*features(t[1]),*features(t[2]))))


def explain(rows, want_json=False):
    """Independent literal enumeration using leaf insertions and Sankoff.
    No byte scores, packed NNI comparisons or grammar-size recursion.
    """
    n = len(rows)-1
    raw = {}
    optimal, wins = brute(rows[0],rows[1:],raw)
    costs = {decode_set(n, k):v for k,v in raw.items()}
    minima = {t for t,v in costs.items() if v==optimal}
    check(len(minima)==len(wins) and len(costs)==trees(n), "literal count")
    splits = {t:frozenset(features(t)) for t in costs}
    clades = {t:frozenset(a|b for a,b in splits[t] if a|b != t[0]) for t in costs}
    delete = defaultdict(set)
    for t,b in clades.items():
        for m in b:
            delete[b-{m}].add(t)
    check(all(len(x)==3 for x in delete.values()), "NNI edge index")
    adj = {t:set().union(*(delete[b-{m}] for m in b))-{t} for t,b in clades.items()}
    def components(pool):
        left = set(pool)
        while left:
            group, wave = set(), {min(left)}
            while wave:
                group |= wave
                left -= wave
                wave = set().union(*(adj[v] for v in wave)) & left
            yield group
    parts = list(components(minima))
    strict = {t for t,s in costs.items() if s > optimal and all(costs[v]>s for v in adj[t])}
    def accepted(pool, features):
        union = set().union(*(features[t] for t in pool))
        return {t for t,f in features.items() if f <= union}
    def pairs(pool, values):
        seen = set(q for t in minima for q in combinations(sorted(values[t]),2))
        return {t for t in pool if all(q in seen for q in combinations(sorted(values[t]),2))}
    span = accepted(minima, clades)
    mixed = accepted(minima, splits)
    p = pairs(mixed,clades)
    q = pairs(mixed,splits)
    check(minima <= q <= p <= mixed <= span, "bad literal closure")
    island = len(parts)>1
    wrong = mixed != minima
    flags = dict(tie=len(minima)>1, clades=span!=minima, pooled=wrong, islands=island,
                 separate=island and all(len(c)==1 for c in parts),
                 combined=island and wrong, connected_pool=not island and wrong,
                 island_pool=island and wrong and any(accepted(c,splits)!=c for c in parts),
                 pairs=p!=minima, two_rules=q!=minima, strict_trap=bool(strict),
                 unique_trap=bool(strict) and len(minima)==1)
    result = dict(price=optimal, wins=len(minima), components=len(parts), largest=max(map(len,parts)),
                  clades=len(span), pooled=len(mixed), traps=len(strict))
    if not want_json:
        return result,flags
    result.update(rows=rows, all_scores=sorted(Counter(costs.values()).items()),
                  examples=[encode(min(g)) for g in parts], component_sizes=list(map(len,parts)),
                  after_clade_pairs=len(p), after_rule_pairs=len(q))
    if island:
        for i,group in enumerate(parts):
            outside = accepted(group,splits)-minima
            if outside:
                t = min(outside)
                result["component_false_positive"] = {
                        "component":i,"tree":encode(t),"score":costs[t],
                        "donors":[[list(z),encode(min(v for v in group if z in splits[v]))]
                                  for z in sorted(splits[t])]}
                break
    if strict:
        t = min(strict)
        result["trap"] = {"start":encode(t), "score":costs[t],
                          "neighbors":[[encode(x),costs[x]] for x in sorted(adj[t])]}
    for label,subset,source,order in (("rule_pairs",q,splits,2),("clade_pairs",p,clades,2),
                                      ("rules",mixed,splits,1),("spans",span,clades,1)):
        if subset-minima:
            t = min(subset-minima)
            donor = {}
            for v in sorted(minima):
                for test in combinations(sorted(source[t]),order):
                    if source[v].issuperset(test):
                        donor.setdefault(str(test),encode(v))
            check(len(donor)==comb(len(source[t]),order), "proof gap")
            result["false_positive"] = {"test":label, "tree":encode(t), "score":costs[t],
                                        "cover":[[list(z),encode(min(v for v in minima if source[v].issuperset(z)))]
                                                 for z in combinations(sorted(source[t]),order)],
                                        "winning_neighbors":[encode(v) for v in sorted(adj[t]&minima)]}
            break
    return result, flags


def verify_first(src, dest):
    summary = records(src/"s31-census-summary.tsv")
    claimed, priced = set(), {}
    evidence = {}
    for r in records(src/"s31-census-first.tsv"):
        key = event,bound,guard = r["event"],int(r["bound"]),r["rows"]
        check(key not in claimed, "repeated minimum")
        claimed.add(key)
        rows = names(r)
        if rows not in priced:
            priced[rows] = explain(rows)
        values, flags = priced[rows]
        check(flags[event] and all(int(r[k])==v for k,v in values.items()), "incorrect example")
        check(guard=="all" or condition(rows)==guard, "wrong stratum")
        length = len(rows[0])
        actual = max(len(set(c)) for c in zip(*rows,strict=True))
        check(actual<=bound and rows[0]=="A"*length, "unanchored word")
        check((len(rows)-1,length,actual)==
              min((int(s["n"]),int(s["sites"]),int(s["actual"])) for s in summary
                  if int(s["actual"])<=bound and guard in ("all",s["relation"]) and int(s[event])),
              "omitted smaller witness")
        if (bound,guard,event) in ((4,"all","unique_trap"),(4,"all","islands"),
                                    (2,"distinct","pairs"),(2,"distinct","combined"),
                                    (2,"distinct","two_rules"),(2,"distinct","island_pool")):
            evidence[event] = explain(rows,True)[0]
        if (bound,guard,event) in ((4,"distinct","two_rules"), (4,"all","pooled")):
            evidence[event+"_dna"] = explain(rows,True)[0]
    for event in NAMES:
        for bound in range(2,5):
            for guard in ("all","distinct","twins","ancestor","both"):
                present = any(int(s["actual"])<=bound and int(s[event]) and
                              guard in ("all",s["relation"]) for s in summary)
                check(((event,bound,guard) in claimed)==present, "missing extreme")
    extra, flags = explain(EXTRA,True)
    check(flags["unique_trap"] and condition(EXTRA)=="both", "outside regular layer")
    evidence["replicated"] = extra
    check("component_false_positive" in evidence["island_pool"],"wrong mixing")
    untested = set(claimed)
    for r in records(src/"s31-min-claims.tsv"):
        key = event,bound,guard = r["event"],int(r["bound"]),r["rows"]
        untested.remove(key)
        n,w,k = (int(r[s]) for s in ("n","sites","colors"))
        n0 = tip_floor(event,guard)
        data = names(r)
        check(n==n0==int(r["tip_floor"])==len(data)-1 and w==len(data[0])
              and k==max(len(set(c)) for c in zip(*data,strict=True))
              and k<=bound and guard in ("all",condition(data)), "wrong claim shape")
        if data==EXTRA:
            check(event=="unique_trap" and r["source"]=="extra","wrong extra predicate")
            stats = extra
        else:
            stats, predicates = priced[data]
            check(predicates[event] and r["source"]=="census","wrong recorded predicate")
        check((int(r["optimum"]),int(r["count"]))==(stats["price"],stats["wins"]),
              "wrong minimum price")
        widths = {i:m for a,m,l,h in LAYERS if a==n for i in range(l,h+1)}
        check(all(widths.get(i,0)>=bound for i in range(1,w))
              and widths.get(w,0)>=k-1, "coverage gap")
        limit = max(i for i,j in widths.items() if j>=bound)
        check(int(r["complete_to"])==limit and r["evidence"]=="certified"
              and not any(int(s["n"])==n and int(s["actual"])<=bound
                          and (int(s["sites"]),int(s["actual"])) < (w,k)
                          and guard in ("all",s["relation"]) and int(s[event])
                          for s in summary), "unsupported minimum")
    check(not untested,"unclaimed scope")
    (dest/"s31-census-witnesses.json").write_text(json.dumps(evidence,indent=2,sort_keys=True)+"\n")
    print("verified",len(claimed),"minimum entries on",len(priced),"distinct inputs",flush=True)


def verify_panel(src):
    assert_lock(src)
    counts, literal = defaultdict(Counter),defaultdict(dict)
    for a in records(src/"s31-census-histogram.tsv"):
        counts[a["case"]][int(a["score"])] += int(a["trees"])
    for a in records(src/"winners.tsv"):
        literal[a["case"]][a["tree"]] = int(a["component"])
    panel = records(src/"s31-census-walk.tsv")
    expected = {name:(rows,tree) for name,rows,tree in held()}
    policy = {(a["event"],int(a["bound"]),a["rows"]):a for a in records(src/"s31-census-first.tsv")}
    small = dict(PILOTS)
    for event,bound,guard in SAMPLES:
        small[f"{event.replace('_','-')}-{bound}-{guard}"] = names(policy[event,bound,guard])
    seen, plants = {}, {}
    for row in panel:
        case = row["case"]
        n = int(row["n"])
        h, winners = counts.pop(case), literal.pop(case)
        best = min(h)
        data = names(row)
        all_ = (1 << n)-1
        check(len(data)==n+1 and all(len(s)==int(row["sites"]) for s in data), "observation shape")
        values = {decode(t,all_):k for t,k in winners.items()}
        start = decode(row["start"],all_)
        check(price(data,start)==int(row["score"]) and all(price(data,t)==best for t in values),
              "wrong price")
        check(best==int(row["optimum"]) and h.total()==trees(n)
              and len(values)==h[best]==int(row["count"]), "wrong count")
        parts = links(values)
        check(len(parts)==int(row["components"]) and
              all(values[t]==i for i,group in enumerate(parts) for t in group), "NNI groups")
        pool = defaultdict(set)
        for t in values:
            for a,b in features(t):
                pool[a|b].add((a,b))
        @cache
        def size(m):
            return sum(size(a)*size(b) for a,b in pool[m]) if m in pool else 1
        check(size(all_)==int(row["pooled"]), "pooled count")
        seen[case] = values
        if row["split"]=="held":
            check(expected.pop(case)==(data,start),"replaced held start")
        elif case.startswith("planted-"):
            j = int(case.split("-")[1])
            a,b,k = PLANTS[j]
            n0 = len(PILOTS[a])-1
            check(data==planted(PILOTS[a], PILOTS[b], k), "changed plant")
            check(set(values)=={pair(t,shift(v,n0)) for t in seen[a] for v in seen[b]}, "product gap")
            wanted = (shuffle(n,f"S31/plant/{j}") if j in (1,2) else
                      pair(min(seen[a]),shift(min(seen[b]),n0)))
            check(start==wanted, "planted start")
            plants[j] = data
        else:
            check(data==small.pop(case),"changed development case")
            audit = {}
            brute(data[0],data[1:],audit)
            check(Counter(audit.values())==h, "Sankoff histogram")
            if "trap" in case:
                clades = sorted(a|b for a,b in features(start))
                check(int(row["score"]) > best and all(s>int(row["score"]) for z,s in audit.items()
                      if len(set(z)-set(clades))==1), "no local barrier")
            else:
                check(min(values)==start, "wrong first optimum")
    check(len(panel)==28 and len(plants)==4 and not small and not expected and not counts
          and not literal, "missing panel")
    print("verified all 28 walk inputs and named sets against locked counts",flush=True)


def run(src, verify):
    verify_panel(src)
    with TemporaryDirectory() as work:
        dest = Path(work) if verify else src
        verify_totals(src,dest)
        verify_first(src,dest)
        if verify:
            for item in dest.iterdir():
                check(item.read_bytes()==(src/item.name).read_bytes(), "receipt mismatch")


if __name__=="__main__":
    cli = ArgumentParser(description=__doc__)
    cli.add_argument("src", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.src,args.check)
