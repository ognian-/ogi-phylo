"""Native S31 experiments. Verify entire small languages and symbolic large controls."""
from argparse import ArgumentParser
from collections import defaultdict
from hashlib import sha256
from itertools import product
from math import prod
from pathlib import Path
import json
import subprocess

from campaign import table
from optimal import brute, check, clades, literal, trees
from s31_census_path import Family, path, path_count
from u29_region import encode, nodes
from u30_run import rows

PILOT = "larch3-minimal-pilot.HnWA6NNd"
HEADER = ("case panel n width method status work score trees seed clades arity chart replay nodes "
          "floor packed relaxed active compiled partitions grid added prepass explicit source grammar")
OPTIONS = ["--memory-mib", "768", "--seconds", "300"]
CYCLE = ("AC", "CA", "CG", "GC", "GG")


def double(n):
    return prod(range(1, 2*n-2, 2))


def copies(k, repeat):
    block = 2+repeat
    return ("A"*(k*block), [(f"g{i:02d}{name}", "A"*(i*block)+x+"C"*repeat+"A"*((k-i-1)*block))
                            for i in range(k) for name, x in zip("abcde", CYCLE, strict=True)])


def key(t):
    return tuple(sorted(k[0] for k in nodes(t) if len(k) == 3))


def expand(folder, n, explicit, forbidden):
    # Independent evaluation. With forbidden masks, count derivations
    # avoiding all of them. A REFINE may hide one, so ignoring those
    # implicit cuts is conservative for an upper bound on avoidance.
    counts, avoid, masks, common, bank = [], [], [], [], []
    for line in (folder/"grammar.tsv").read_text().splitlines()[1:]:
        index, op, raw, children = line.split("\t")
        m = int(raw, 16)
        check(int(index) == len(counts), "bad grammar order")
        ids = [] if children == "-" else list(map(int, children.split(",")))
        labels = [masks[j] for j in ids]
        if op == "leaf":
            check(int(index) < n and m == (1 << int(index)) and not ids, "wrong named leaf")
            value = upper = 1
            must, named = set(), {()}
        elif op == "choice":
            check(len(ids) >= 2 and set(labels) == {m}, "wrong choice")
            value = sum(counts[j] for j in ids)
            upper = sum(avoid[j] for j in ids)
            must = set.intersection(*(common[j] for j in ids))
            named = set.union(*(bank[j] for j in ids)) if explicit else None
        else:
            check(len(ids) >= 2 and op == ("join" if len(ids) == 2 else "refine") and
                  sum(labels) == m and sum(v.bit_count() for v in labels) == m.bit_count(),
                  "bad partition")
            value = double(len(ids))*prod(counts[j] for j in ids)
            upper = double(len(ids))*prod(avoid[j] for j in ids)
            must = {m}.union(*(common[j] for j in ids))
            named = None
            if explicit:
                local = [tuple(sum(x for j, x in enumerate(labels) if (s >> j) & 1)
                               for s in clades(t)[1]) for t in trees(len(ids))]
                named = {tuple(sorted(v for part in pieces for v in part))
                         for pieces in product(local, *(bank[j] for j in ids))}
        check(not explicit or len(named) == value, "ambiguous language")
        counts.append(value)
        avoid.append(0 if m in forbidden else upper)
        common.append(must)
        masks.append(m)
        bank.append(named)
    check(masks[-1] == (1 << n)-1 and (not forbidden or avoid[-1] == 0), "unconstrained loser")
    return counts[-1], common[-1], bank[-1], len(counts)


def cases(census, data):
    winners = defaultdict(set)
    for row in rows(census/"winners.tsv"):
        winners[row["case"]].add(tuple(sorted(map(int, row["tree"].split(",")))))
    def star(ua, tips):
        return literal(ua, [(f"t{i:03d}", x) for i, x in enumerate(tips)])
    for z in rows(census/"s31-census-walk.tsv"):
        x = z["tips"].split(",")
        yield (z["case"], z["split"], z["ua"], x, star(z["ua"], x), int(z["optimum"]),
               int(z["count"]), winners[z["case"]], set(), set(), True)
    cube = ["".join(w) for w in product("AC", repeat=3)][1:]
    score, answers = brute("AAA", cube)
    yield "cube", "rules", "AAA", cube, star("AAA", cube), score, len(answers), answers, set(), set(), True
    pilot = data/PILOT
    for n in (5, 6, 10, 17, 18, 63, 64, 65, 97, 127):
        x = list("CCGG"+"A"*(n-4))
        if n in (5, 10, 17):
            raw = (pilot/f"optimal-{n}.pb").read_bytes()
        else:
            # Exercise high mask words and named, nonconsecutive twins.
            x[1], x[-1] = x[-1], x[1]
            x[3], x[-2] = x[-2], x[3]
            raw = star("A", x)
        yield (f"perfect-{n}", "perfect", "A", x, raw, 2, double(n-2)+4*double(n-3),
               brute("A", x)[1] if n <= 6 else None, set(), set(), n in (5,17,65))
    for k, repeats in ((2, (1,)), (3, (1, 3, 4)), (4, (1, 4, 5)), (5, (1,)),
                       (8, (1,)), (12, (1,)), (13, (1,)), (16, (1,)), (25, (1,))):
        for repeat in repeats:
            ua, labels = copies(k, repeat)
            x = [v for _, v in labels]
            raw = literal(ua, labels)
            old = pilot/f"block-{k}-{repeat}.pb"
            if old.exists():
                check(old.read_bytes() == raw, "different pilot")
            expected = None
            if k <= 4:
                block = brute("AA", CYCLE)[1]
                upper = [tuple(sum(31 << (5*j) for j in range(k) if s >> j & 1)
                               for s in clades(t)[1]) for t in trees(k)]
                parts = [[tuple(m << (5*j) for m in w) for w in block] for j in range(k)]
                expected = {tuple(sorted(m for v in z for m in v)) for z in product(upper, *parts)}
            yield (f"cycle-{k}-{repeat}", "grid", ua, x, raw, k*(5+repeat), 6**k*double(k),
                   expected, {31 << (5*j) for j in range(k)}, set(), k <= 5 or k == 12)
    for repeat, seq in [(1, range(1, 8)), (2, (1,2,3,4,5,6,7,9,12,16,24,31,40,62))]:
        for q in seq:
            ua, *x = path(q, copies=repeat)
            count = path_count(q, repeat)
            expected = None
            if count <= 20000:
                model = Family(q, repeat)
                expected = {key(model.unrank(i)) for i in range(count)}
            tail = ((1 << len(x))-1)
            markers, reject = set(), set()
            if repeat == 2:
                for j in range(q+1):
                    if j:
                        markers.add(tail)
                    reject.add(tail ^ (1 << (2*j+1)))
                    tail ^= 3 << (2*j)
                check(count == 3**(q+1)-2**(q+1), "path formula")
            yield (f"path-{q}-{repeat}", "path", ua, x, star(ua, x), q+1+q*repeat+2,
                   count, expected, markers, reject, repeat == 2 and q <= 9)


def invoke(tool, args, allowed=()):
    p = subprocess.run([tool, *args], text=True, capture_output=True, timeout=330,
                       env={"PATH":"/nonexistent", "LC_ALL":"C"})
    if p.returncode:
        check(p.returncode > 0 and any(x in p.stderr for x in allowed), str((args,p.stderr)))
        return json.loads(p.stderr)
    return json.loads(p.stdout)


def experiment(tool, folder, data, census):
    folder.mkdir()
    report, refusals = [], []
    for case, panel, ref, obs, raw, score, count, exact, markers, forbid, compare in cases(census, data):
        n = len(obs)
        src = folder/(case+".pb")
        src.write_bytes(raw)
        digest = sha256(raw).hexdigest()
        prefix = case, panel, n, len(ref)
        for tag in (["old"] if compare else [])+["decompose"]+(
                ["factored"] if case in ("cycle", "cube", "perfect-17", "path-6-2", "cycle-4-1") else []):
            dest = folder/(case+"-"+tag)
            cap = 1000000000 if n >= 64 else 60000000
            opts = ["--source",src,"--direct",*OPTIONS,"--work",str(cap)]
            if tag != "old":
                opts.append("--decompose")
            if tag == "factored":
                opts.append("--factor")
            rec = invoke(tool, ["optimal-topologies","--out",dest,*opts],
                         ("work limit reached","region exceeds 16 units"))
            if not rec["complete"]:
                check(not dest.exists() and (tag == "old" or case.endswith("-1") and panel == "path"),
                      f"unexpected refusal {case} {rec}")
                refusals.append((*prefix, tag, rec["error"], rec["work"], rec["offset"]))
                report.append((*prefix, tag, "refused", rec["work"], *(["-"]*18), digest, "-"))
                print(case, tag, rec["error"], flush=True)
                continue
            check(invoke(tool, ["verify-topologies","--result",dest,*opts])["complete"], "failed replay")
            r = json.loads((dest/"RESULT.json").read_bytes())
            d = r.get("decomposition", {})
            check((tag != "old") == bool(d) and r["complete"] and r["global_coverage"] and
                  r["source_sha256"] == digest and int(r["represented_trees"]) == count and
                  r["minimum_changes"] == score <= r["insertion_upper"], case)
            size, must, named, ops = expand(dest, n, exact is not None, forbid)
            verified = int(exact is not None)
            check(size == count and markers <= must and (not verified or named == exact), "wrong family "+case)
            if d:
                check(d["site_floor"] <= d["packed_floor"] <= d["relaxed_floor"] <= score and
                      d["packed_floor"] == d["site_floor"]+sum(z["extra"]*z["copies"] for z in d["pairs"])
                      and all(z.get("omission_floor",r["insertion_upper"]+1) > r["insertion_upper"]
                              for z in r["exclusions"]), "unsafe premise "+case)
                check(panel != "perfect" or d["compiled"], "lost perfect decomposition")
                check(panel != "grid" or d["packed_floor"] == score, "lost grid credit")
                check(panel != "path" or case.endswith("-1") or d["relaxed_floor"] == score,
                      "lost path credit")
            fields = "site_floor packed_floor relaxed_floor active_tips compiled partitions grid_clades added_clades work"
            report.append((*prefix, tag, "complete", rec["work"], score, count, r["insertion_upper"],
                           r["forced_clades"], r["max_table_arity"], r["chart_work"], r["replay_work"], ops,
                           *(d.get(k,"-") for k in fields.split()), verified, digest,
                           sha256((dest/"grammar.tsv").read_bytes()).hexdigest()))
            print(case, tag, "ok", score, count, ops, flush=True)
    check(all(len(z) == len(HEADER.split()) for z in report), "report width")
    table(folder/"s31-repair.tsv", HEADER, report)
    table(folder/"s31-refusals.tsv", "case panel n width method reason work offset", refusals)


if __name__ == "__main__":
    p = ArgumentParser(description=__doc__)
    for k in ("tool","folder","data","census"):
        p.add_argument(k, type=Path)
    a = p.parse_args()
    experiment(a.tool, a.folder, a.data, a.census)
