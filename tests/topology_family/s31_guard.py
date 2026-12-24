"""S31 mixed-weight exclusions, legality, disjointness and failure controls."""
from argparse import ArgumentParser
from hashlib import sha256
from itertools import combinations_with_replacement
from pathlib import Path
from random import Random
import json
import shutil
import subprocess
import tempfile

from campaign import table
from optimal import brute, check, literal
from s31_bounds import bound
from s31_repair import expand, invoke


def columns(n, prefix="A"):
    if len(prefix) == n+1:
        yield prefix
    else:
        for x in "ACGT"[:len(set(prefix))+1]:
            yield from columns(n, prefix+x)


def fixtures():
    yield "ternary", 7, ["AAACCCGG", "ACGACGAC"]
    for n in range(2, 6):
        for c in columns(n):
            yield "single", n, [c]
        if n <= 4:
            for a,b in combinations_with_replacement(columns(n),2):
                yield "pair", n, [a,b]
    # The cheap split is disjoint from a heavier split. Dropping the
    # heavy split first gives an invalid envelope for the cheap one.
    yield "regression", 4, ["AAACC","AAACC","AACAC","ACACA","ACCAA"]
    rng = Random("S31/mixed")
    for n in (4,5,6):
        pool = list(columns(n))
        for _ in range(96):
            cols = []
            for x in rng.sample(pool, rng.randrange(2,8)):
                cols.extend([x]*rng.randrange(1,5))
            rng.shuffle(cols)
            yield "weighted", n, cols
    # Multiple independent color groups and passive named leaves.
    for n in (5,6):
        for _ in range(64):
            p = rng.sample(range(n), n)
            cols = []
            for j in range(2):
                a = ["A"]*(n+1)
                for k,letter in enumerate("CCGG"):
                    a[1+p[(2*j+k)%n]] = letter
                cols.append("".join(a))
            yield "cross", n, cols


def control(tool, out):
    with tempfile.TemporaryDirectory() as d:
        folder = Path(d)
        src, dest = folder/"x.pb", folder/"y"
        args = ["optimal-topologies","--source",src,"--out",dest]
        options = ["--direct","--decompose","--work","100000000"]
        groups, digests = {}, {}
        for tag, n, cols in fixtures():
            ref, *tips = map("".join, zip(*cols, strict=True))
            src.write_bytes(literal(ref, [(str(i),x) for i,x in enumerate(tips)]))
            costs = {}
            best, winners = brute(ref, tips, costs)
            if tag == "ternary":
                check((best, len(winners)) == (7, 1860), "unexpected rule obstruction")
            check(invoke(tool, args+options)["complete"], "guard stopped")
            r = json.loads((dest/"RESULT.json").read_bytes())
            proof = r["decomposition"]
            expected, _, omission = bound(ref, tips, r["insertion_upper"])
            check(all(proof[k] == v for k,v in expected.items()) and proof["relaxed_floor"] <= best,
                  "wrong mixed-weight bound "+str(cols))
            if tag == "regression":
                check(proof["relaxed_floor"] == 6 and best == 7, "unequal-weight control changed")
            for m, lb in omission.items():
                check(min(v for key,v in costs.items() if m not in key) >= lb,
                      "invalid omission "+str((cols,m,lb)))
            count, must, named, ops = expand(dest, n, True, set())
            check(r["minimum_changes"] == best and count == len(winners) and named == winners and
                  {m for m,v in omission.items() if v > r["insertion_upper"]} <= must,
                  "literal mismatch "+str(cols))
            values = groups.setdefault((tag,n), [0]*8)
            receipts = (1,len(costs),count,int(proof["compiled"]),proof["added_clades"],
                        len(omission),len(proof["pairs"]),ops)
            for i,k in enumerate(receipts):
                values[i] += k
            digests.setdefault((tag,n),sha256()).update((dest/"RESULT.json").read_bytes())
            shutil.rmtree(dest)
        for opts in (["--decompose"],["--direct","--decompose","--decompose"],
                     ["--direct","--decompose","--certificate",folder]):
            p = subprocess.run([tool,*args,*opts],capture_output=True,timeout=10)
            check(p.returncode == 2 and not dest.exists(), "accepted invalid options")
        rec = invoke(tool,args+["--direct","--decompose","--work","10"],("work limit reached",))
        check(not rec["complete"] and not dest.exists(), "partial output escaped")
        check(invoke(tool,args+options)["complete"], "no control")
        result = dest/"RESULT.json"
        old = result.read_bytes()
        forged = json.loads(old)
        forged["decomposition"]["relaxed_floor"] += 1
        result.write_text(json.dumps(forged,separators=(",",":"))+"\n")
        verify = [tool,"verify-topologies","--source",src,"--result",dest,*options]
        bad = subprocess.run(verify,capture_output=True,timeout=10)
        result.write_bytes(old)
        check(bad.returncode > 0 and invoke(tool,verify[1:])["complete"], "forged proof survived")
    table(out/"s31-guards.tsv", "series n inputs trees winners compiled added omissions pairs nodes sha256",
          [(*key,*v,digests[key].hexdigest()) for key,v in groups.items()])
    print(sum(z[0] for z in groups.values()), "exact families", flush=True)


if __name__ == "__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("tool", type=Path)
    p.add_argument("out", type=Path)
    a = p.parse_args()
    control(a.tool.resolve(), a.out)
