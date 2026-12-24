"""Cross-check deterministic receipts, result totals and per-site replay."""
from argparse import ArgumentParser
from collections import Counter, defaultdict
from pathlib import Path
from tempfile import TemporaryDirectory

from optimal import check
from s31_census import save
from s31_census_core import price
from s31_census_verify import decode
from s32_separator_cases import panels
from s32_separator_exact import dump
from s32_separator_mass import anatomy, sum_mass
from s32_separator_min import scan
from s32_separator_native import run as native_table, TABLE as NATIVE
from s32_separator_study import rows, invalid, COLUMNS
from s32_separators import Compiler, signals


def index(root,name):
    return {r["case"]:r for r in rows(root/("s32-separator-"+name+".tsv"))}


def groups(root,name):
    bank = defaultdict(list)
    for r in rows(root/("s32-separator-"+name+".tsv")):
        bank[r["case"]].append(r)
    return bank


def audit(root, scratch):
    scores = index(root,"scores")
    claims = index(root,"verify")
    compiled = index(root,"compile")
    premises = index(root,"inputs")
    queries = groups(root,"queries")
    sites = groups(root,"sites")
    supports = groups(root,"support")
    limits = index(root,"limits")
    passed = []
    for z in panels():
        data = z.rows
        label = z.name
        n = len(data)-1
        raw = premises.pop(label)
        check((raw["ua"],*raw["tips"].split(","))==data,"input mismatch")
        options = signals(data)
        check(options and options[0]==z.signal==int(raw["signal"]),"undetected case")
        s = scores.pop(label)
        verify = claims.pop(label)
        build = compiled.pop(label)
        ablation = limits.pop(label)
        ms,weight,_,_,_,_ = anatomy(data,z.signal)
        optimum,mass,moments,_,_ = sum_mass(data,z.signal)
        check(all(int(v["score"])==optimum and int(v["trees"])==mass and int(v["tips"])==n
                  for v in (s,verify,build)) and int(s["nodes"])==int(build["reachable"])
              and int(ablation["unrestricted"])==mass,"wrong model count")
        record = supports.pop(label,[])
        actual = {int(r["mask"],16):(int(r["copies"]),int(r["present"]),int(r["absent"]))
                  for r in record}
        check(len(actual)==len(record)==len(ms)-1 and
              all(actual[k]==(w,moments[k],mass-moments[k])
                  for k,w in zip(ms[1:],weight[1:],strict=True)),"marker support")
        total = Counter()
        for j,(col,r) in enumerate(zip(zip(*data,strict=True),sites.pop(label),strict=True)):
            check(int(r["site"])==j,"site order")
            if j==z.signal:
                kind = "signal"
                wanted = mass+sum(moments.values())
            elif sum(x>=2 for x in Counter(col).values())>=2:
                kind = "marker"
                mask = sum(1<<i for i,x in enumerate(col[1:]) if x!=col[0])
                wanted = 2*mass-moments[mask]
                check(mask==int(r["mask"],16),"wrong marker")
            else:
                kind = "invariant"
                wanted = (len(set(col))-1)*mass
            check(r["kind"]==kind and wanted==int(r["score_sum"]),"Fitch support mismatch")
            total[kind] += wanted
        check(sum(total.values())==mass*optimum==int(s["score_sum"]) and
              (total["signal"],total["marker"],total["invariant"])==
              tuple(int(s[k]) for k in ("signal_sum","marker_sum","constant_sum")),
              "aggregate score mismatch")
        probes = queries.pop(label)
        check({int(t["rank"]) for t in probes}=={0,mass//2,mass-1},"missing endpoint")
        for t in probes:
            sample = decode(t["tree"],(1<<n)-1)
            check(price(data,sample)==optimum==int(t["price"]),"wrong literal price")
        if int(build["reachable"])<=10000:
            model = Compiler.discover(data)
            dump(model.graph,scratch/"repro.tsv")
            check((scratch/"repro.tsv").read_bytes()==(root/"grammar"/(label+".tsv")).read_bytes(),
                  "recompile mismatch")
            for t in probes:
                sample = decode(t["tree"],(1<<n)-1)
                check(model.graph.rank(sample)==int(t["rank"]) and
                      model.graph.unrank(int(t["rank"]))==sample,"rank mismatch")
            for j in options[1:]:
                other = Compiler(data,j)
                check(other.graph.count==mass and other.score==optimum and
                      other.graph.supports()==model.graph.supports(),"conflicting legal signals")
        passed.append((label,",".join(map(str,options)),len(options),int(s["nodes"])<=10000))
    check(not any((scores,claims,compiled,premises,queries,sites,supports,limits)),"extra case")
    scan(scratch)
    save(scratch/"s32-separator-native.tsv",NATIVE,native_table(None,root,False))
    save(scratch/"s32-separator-invalid.tsv",COLUMNS["invalid"],invalid())
    for name in ("native","invalid","min","census"):
        path = "s32-separator-"+name+".tsv"
        check((scratch/path).read_bytes()==(root/path).read_bytes(),"changed "+name)
    print("verified",len(passed),"all-optima counts, supports and score sums,",
          sum(v[-1] for v in passed),"full chart recompilations,",sum(v[2]>1 for v in passed),
          "alternate signal choices")


if __name__=="__main__":
    cli = ArgumentParser(description=__doc__)
    cli.add_argument("out",type=Path)
    with TemporaryDirectory() as work:
        audit(cli.parse_args().out,Path(work))
