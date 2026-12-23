"""Small independent checks on the modular stop and dictionary transfer."""
from itertools import product
from pathlib import Path
import sys
from random import Random
from types import SimpleNamespace
from a19_repack import check,records
from a19_repack_rows import CAP,DEN
from a21_forecast import key
from a23_forecast_checks import test
from a23_forecast_circuits import pack,replay
from a24_forecast_bank import Screen
from a24_forecast_search import charge


def consistency():
    rng = Random(2401)
    for _ in range(150):
        n = rng.randint(1,5)
        system = [(rng.randint(1,30),tuple((i,rng.randint(1,4)) for i in range(1,n+1)
                  if rng.randrange(3)),rng.randint(0,8)) for _ in range(rng.randint(1,12))]
        for cap in (0,5,21,30,70,200):
            value,proof = charge(system,cap,"mixed")
            check(value==replay(system,proof),"wrong debit")
            full,unused = pack(system,cap)
            check((value>cap)==(full>cap),"early stop hid a closure")
            value,proof = charge(system,cap,"binary")
            check(value==replay(system,proof),"wrong parity debit")
            check(proof=="-" or all(x.startswith("2,") for x in proof.split(";")),"wrong prime")


def relicense():
    # An option is a single bit, with adjacent bits at a conflict.
    atlas = SimpleNamespace(groups={1:(1,2),2:(4,8),3:(16,32)},kills=lambda x:((x<<1)|(x>>1)))
    bank = [(1,2),(2,3),(1,3),(1,2,3)]
    gate = Screen(atlas,bank)
    for drop in range(64):
        live = {j:[x for x in xs if not x&drop] for j,xs in atlas.groups.items()}
        expected = set()
        for i,q in enumerate(bank):
            if not all(live[j] for j in q):
                continue
            def joined(js):
                return any(all(not atlas.kills(x)&y for k,x in enumerate(z) for y in z[k+1:])
                           for z in product(*(live[j] for j in js)))
            if not joined(q) and (len(q)==2 or not expected):
                expected.add(i)
        check(gate.legal(SimpleNamespace(drop=drop))==expected,"lost support after sign edit")


def audit(run):
    """Independent stack walk of the stored proof shape, after digest checks."""
    def addresses(name):
        return {key(r) for r in records(run/f"{name}.tsv")}
    def replay_tree(row,it):
        pending = ["0"]
        failed = False
        for _ in range(int(row["nodes"])):
            node = next(it)
            check(not failed and pending and pending.pop()==node["branch"] and
                  all(node[x]==row[x] for x in ("rank","box","piece","path","arm")),
                  "missing child or jumped to a sibling")
            strict = int(node["numerator"])+int(node["bonus"])>CAP*DEN
            if int(node["split"]):
                check(not strict,"split a strict leaf")
                pending.extend(node["branch"]+s for s in ("R","L"))
            else:
                failed = not strict
        check(not pending or failed or row["nodes"]==row["budget"],"unvisited sibling")
        check((not pending and not failed)==(row["closed"]=="1"),"incomplete exclusion")
        return row["closed"]=="1"
    def arm(name):
        covered = set()
        for lo in (1,49):
            tag = f"steps-{lo}" if name=="search" else f"{name}-{lo}-steps"
            it = records(run/f"{tag}.tsv")
            for row in records(run/f"{name}-{lo}.tsv"):
                if replay_tree(row,it):
                    covered.add(key(row))
            check(next(it,None) is None,"unused node")
        return covered
    covered = arm("search")
    for lo in (1,49):
        strict = {key(r) for r in records(run/f"lp-{lo}-prices.tsv") if r["strict"]=="1"}
        check(strict==addresses(f"lp-{lo}-excluded"),"wrong signed LP list")
        covered |= strict
    check(covered==addresses("primary-excluded"),"different primary decisions")
    covered |= arm("extended")
    for lo in (1,1437):
        strict = {key(r) for r in records(run/f"bank-{lo}-prices.tsv") if r["strict"]=="1"}
        check(strict==addresses(f"bank-{lo}-excluded"),"wrong transferred LP list")
        covered |= strict
    extra = arm("transfer")-covered
    check(extra==addresses("transfer-extra") and covered|extra==addresses("excluded"),
          "different merged decisions")
    example = list(records(run/"d10-forecast-example.tsv"))
    signatures = []
    for path in ("0LRLRRL","0LRLRRR"):
        part = [r for r in example if r["branch"]==path]
        check(len(part)==9 and all(int(r["weight"])>=int(r["debit"]) for r in part),
              "wrong example capacity")
        parity = []
        residue = 0
        for r in part:
            term = int(r["rhs"])%2
            for t in r["coefficients"].split(","):
                i,v = map(int,t.split("="))
                term ^= (v%2)<<i
            parity.append(term)
            residue ^= term
        check(residue==1,"consistent parity example")
        signatures.append(sorted(parity))
    check(len(example)==18 and signatures[0]==signatures[1],"different parity systems")
    print("verified complete branch coverage for",len(covered|extra),"distinct exclusions")


if __name__=="__main__":
    if len(sys.argv)==2:
        audit(Path(sys.argv[1]))
    else:
        test()
        consistency()
        relicense()
        print("verified 900 mixed decisions against full packing and 64 support perturbations")
